/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: engine.cpp  
 *   Copyright (c) 2023-2024 scofieldzhu
 *  
 *   MIT License
 *  
 *   Permission is hereby granted, free of charge, to any person obtaining a copy
 *   of this software and associated documentation files (the "Software"), to deal
 *   in the Software without restriction, including without limitation the rights
 *   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *   copies of the Software, and to permit persons to whom the Software is
 *   furnished to do so, subject to the following conditions:
 *  
 *   The above copyright notice and this permission notice shall be included in all
 *   copies or substantial portions of the Software.
 *  
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *   SOFTWARE.
 */

#include "engine.h"
#include <algorithm>
#include <exception>
#include <latch>
#include "process.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/basic/dbg_tracker.h"

namespace agv::core {

    namespace
    {
        std::atomic<uint64_t> stNextEngineId{1};
        // interval=0 的成功循环维持原语义；失败后默认退避，避免 stop_on_failure=false 时空转重试。
        constexpr std::chrono::milliseconds kLoopFailureBackoff{10};
    }

    Engine::Engine(size_t max_thread_number, size_t max_completed_results)
        :max_completed_results_(max_completed_results == 0 ? kDefaultMaxCompletedResults : max_completed_results),
         thread_pool_(max_thread_number == 0 ? 1 : max_thread_number),
         id_(stNextEngineId.fetch_add(1, std::memory_order_relaxed))
    {
        if(max_thread_number == 0){
            AGV_LOG_ERROR("Engine requires at least one worker thread, using 1");
        }
    }

    Engine::~Engine()
    {
        // 在自身工作线程/循环线程销毁 Engine 会销毁仍在执行的 this；此前为未定义行为。
        // 明确 fail-fast，避免释放后继续使用 worker/循环状态。
        bool from_own_thread = thread_pool_.isWorkerThread();
        if(!from_own_thread){
            std::lock_guard lk(loop_mutex_);
            for(const auto& kv : loop_table_){
                const auto& session = kv.second;
                if(session != nullptr && session->worker.joinable() && session->worker.get_id() == std::this_thread::get_id()){
                    from_own_thread = true;
                    break;
                }
            }
        }
        if(from_own_thread){
            AGV_LOG_CRITICAL("Engine destroyed from its own worker or loop thread; aborting");
            std::terminate();
        }
        shutting_down_.store(true, std::memory_order_release);
        std::vector<std::shared_ptr<LoopSession>> sessions;
        {
            std::lock_guard lk(loop_mutex_);
            for(auto& kv : loop_table_){
                sessions.push_back(kv.second);
            }
            loop_table_.clear();
        }
        for(auto& session : sessions){
            if(session != nullptr && session->token != nullptr){
                session->token->cancel();
                session->wait_cv.notify_all();
            }
        }
        for(auto& session : sessions){
            if(session == nullptr || !session->worker.joinable()){
                continue;
            }
            if(session->worker.get_id() == std::this_thread::get_id()){
                session->worker.detach();
                continue;
            }
            session->worker.join();
        }
        // 先停止线程池：在途任务完成，尚未开始的排队任务被丢弃。
        thread_pool_.shutdown();
        // 丢弃的排队工作不会进入 RunThreadTask；在这里释放过程预占并满足结果句柄，
        // 避免过程永久保留无效引擎预占、调用方等待永远不返回。
        std::vector<std::pair<WkId, WorkSPtr>> pending_works;
        {
            std::lock_guard lk(running_work_table_mutex_);
            pending_works.reserve(running_work_table_.size());
            for(auto& kv : running_work_table_){
                pending_works.emplace_back(kv.first, kv.second);
            }
            running_work_table_.clear();
        }
        for(auto& item : pending_works){
            auto& work_id = item.first;
            auto& work = item.second;
            if(work != nullptr && work->process != nullptr){
                work->process->releaseReservedWork(this, work_id);
            }
            if(work != nullptr){
                work->cancelled.store(true);
                if(work->scope.abort != nullptr){
                    work->scope.abort->cancel();
                }
                WorkResult result;
                result.work_id = work_id;
                result.cancelled = true;
                result.error = "Engine destroyed before work started";
                try{
                    work->prm.set_value(result);
                }catch(const std::future_error&){
                }
                // 与正常完成路径一致地通知回调；此时 shutting_down_ 已置位，重入提交/启动循环会被拒绝。
                try{
                    if(work->result_callback){
                        work->result_callback(result);
                    }else if(work->finish_callback){
                        work->finish_callback(work_id);
                    }
                }catch(const std::exception& e){
                    AGV_LOG_ERROR("Discarded work callback failed, work id:{}, error:{}", work_id, e.what());
                }catch(...){
                    AGV_LOG_ERROR("Discarded work callback failed with unknown exception, work id:{}", work_id);
                }
            }
        }
    }

    struct RunThreadTask
    {
        void operator()()
        {
            _AUTO_FUNC_TRACK_
            // 先在锁内取出 Work 副本，后续通过副本访问，避免并发查表与 erase 竞争
            Engine::WorkSPtr work;
            {
                std::lock_guard lk(current_engine->running_work_table_mutex_);
                auto it = current_engine->running_work_table_.find(current_work_id);
                if(it == current_engine->running_work_table_.end()){
                    return;
                }
                work = it->second;
            }
            using Clock = std::chrono::steady_clock;
            const auto started = Clock::now();
            WorkResult result;
            result.work_id = current_work_id;
            // 任务异常不得逸出线程池工作线程，否则触发 terminate 且 promise 永不满足
            try{
                work->runner_id.store(std::this_thread::get_id());
                // scope 由 commit() 创建并写入 engine/root_work_id/abort，这里不再重复赋值。
                result.success = work->process->execute(work->scope, work->mode);
            }catch(const std::exception& e){
                result.error = e.what();
                AGV_LOG_ERROR("Async process run failed, work id:{}, error:{}", current_work_id, result.error);
            }catch(...){
                result.error = "unknown exception";
                AGV_LOG_ERROR("Async process run failed with unknown exception, work id:{}", current_work_id);
            }
            result.cancelled = work->cancelled.load() || work->scope.isCancelled();
            result.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started);
            // 先登记结果并移出工作表，再满足 promise：否则 wait() 先返回时 getResult() 可能还查不到结果。
            // （wait 在结果表里已能查到已完成工作，回调内再 wait 自身也不会死锁。）
            {
                std::lock_guard lk(current_engine->running_work_table_mutex_);
                current_engine->recordResult(current_work_id, result);
                current_engine->running_work_table_.erase(current_work_id);
            }
            work->process->setLastCompletedWork(current_work_id, current_engine);
            try{
                work->prm.set_value(result);
            }catch(const std::future_error&){
            }
            // 回调异常不得中断 promise 满足与结果登记（二者已在前面完成）
            try{
                if(work->result_callback){
                    work->result_callback(result);
                }else if(work->finish_callback){
                    work->finish_callback(current_work_id);
                }
            }catch(const std::exception& e){
                AGV_LOG_ERROR("Async work callback failed, work id:{}, error:{}", current_work_id, e.what());
            }catch(...){
                AGV_LOG_ERROR("Async work callback failed with unknown exception, work id:{}", current_work_id);
            }
        }
        Engine* current_engine = nullptr;
        WkId current_work_id = kNullId;
    };

    WkId Engine::get(ProcessPtr proc) const
    {
        if(proc){
            std::lock_guard lk(running_work_table_mutex_);
            auto it = std::find_if(
                running_work_table_.begin(), 
                running_work_table_.end(),
                [proc](const auto& pair){
                    return pair.second->process == proc;
                });
            if(it != running_work_table_.end()){
                return (*it).first;
            }
        }
        return kNullId;
    }

    WkId Engine::commit(ProcessPtr p, FinishCallback cb, const ExecutionScope* parent, ProcessRunMode mode)
    {
        return submit(p, std::move(cb), ResultCallback(), parent, mode, nullptr);
    }

    WkId Engine::commit(ProcessPtr p, ResultCallback cb, const ExecutionScope* parent, ProcessRunMode mode)
    {
        return submit(p, FinishCallback(), std::move(cb), parent, mode, nullptr);
    }

    WorkHandle Engine::commitWithResult(ProcessPtr p, const ExecutionScope* parent, ProcessRunMode mode)
    {
        WorkHandle handle;
        handle.work_id = submit(p, FinishCallback(), ResultCallback(), parent, mode, &handle.result);
        if(handle.work_id == kNullId){
            handle.result = std::shared_future<WorkResult>();
        }
        return handle;
    }

    WkId Engine::submit(ProcessPtr p, FinishCallback finish_cb, ResultCallback result_cb, const ExecutionScope* parent,
        ProcessRunMode mode, std::shared_future<WorkResult>* out_future)
    {
        if(p == nullptr){
            AGV_LOG_ERROR("Null process pointer!");
            return kNullId;
        }
        if(shutting_down_.load(std::memory_order_acquire)){
            AGV_LOG_WARN("Engine is shutting down, submission rejected");
            return kNullId;
        }
        auto work = std::make_shared<Work>();
        work->process = p;
        work->mode = mode;
        work->finish_callback = std::move(finish_cb);
        work->result_callback = std::move(result_cb);
        work->fut = work->prm.get_future().share();
        if(out_future != nullptr){
            *out_future = work->fut;
        }
        WkId new_wid = kNullId;
        {
            std::lock_guard lk(running_work_table_mutex_);
            const bool already_running = std::any_of(
                running_work_table_.begin(),
                running_work_table_.end(),
                [p](const auto& pair){
                    return pair.second->process == p;
                }
            );
            if(already_running){
                AGV_LOG_ERROR("Process already running!");
                return kNullId;
            }
            new_wid = work_id_seed_.next();
        }
        // 先在过程级预占，覆盖“已提交但尚未开始执行”的窗口；预占不加引擎锁，避免与过程树锁形成反序。
        if(!p->reserveWork(this, new_wid)){
            AGV_LOG_ERROR("Process:{} is already running or reserved by another engine!", p->iid());
            return kNullId;
        }
        bool reservation_held = true;
        bool work_inserted = false;
        WkId prev_work_id = kNullId;
        uint64_t prev_engine_id = 0;
        try{
            work->scope.engine = this;
            work->scope.root_work_id = new_wid;
            work->scope.abort = std::make_shared<AbortToken>();
            // 在某个执行作用域内提交的异步子工作，继承父令牌/截止时间/循环控制：
            // 父取消 → 子取消（子取消不影响父），父超时同样约束子工作。
            if(parent != nullptr){
                if(parent->abort != nullptr){
                    work->scope.abort->setParent(parent->abort);
                }
                work->scope.has_deadline = parent->has_deadline;
                work->scope.deadline = parent->deadline;
            }
            bool enqueued = false;
            bool duplicate_after_reserve = false;
            {
                std::lock_guard lk(running_work_table_mutex_);
                const bool already_running = std::any_of(
                    running_work_table_.begin(),
                    running_work_table_.end(),
                    [p](const auto& pair){
                        return pair.second->process == p;
                    }
                );
                if(already_running){
                    duplicate_after_reserve = true;
                }else{
                    prev_work_id = p->last_work_id_.load();
                    prev_engine_id = p->last_engine_id_.load();
                    running_work_table_.insert({new_wid, work});
                    work_inserted = true;
                    p->setLastWorkId(new_wid, this);
                    agv::ThreadPool::task_func task_func = RunThreadTask{this, new_wid};
                    // 池正在停止时入队会被丢弃：回滚工作表与该过程最近工作号，避免调用方永远等不到结果。
                    enqueued = thread_pool_.tryEnqueue(std::move(task_func));
                    if(!enqueued){
                        running_work_table_.erase(new_wid);
                        work_inserted = false;
                        if(p->last_work_id_.load() == new_wid && p->last_engine_id_.load() == id_){
                            p->last_work_id_.store(prev_work_id);
                            p->last_engine_id_.store(prev_engine_id);
                        }
                    }
                }
            }
            if(!enqueued){
                p->releaseReservedWork(this, new_wid);
                reservation_held = false;
                if(duplicate_after_reserve){
                    AGV_LOG_ERROR("Process already running!");
                }else{
                    AGV_LOG_ERROR("Submit work:{} failed, thread pool is stopping", new_wid);
                }
                return kNullId;
            }
            reservation_held = false;
            return new_wid;
        }catch(...){
            if(work_inserted){
                std::lock_guard lk(running_work_table_mutex_);
                running_work_table_.erase(new_wid);
                if(p->last_work_id_.load() == new_wid && p->last_engine_id_.load() == id_){
                    p->last_work_id_.store(prev_work_id);
                    p->last_engine_id_.store(prev_engine_id);
                }
            }
            if(reservation_held){
                p->releaseReservedWork(this, new_wid);
            }
            throw;
        }
    }

    void Engine::cancel(WkId w, bool wait_infinite)
    {
        // 在锁内一次性取出 Work 副本，避免 exist() 与 operator[] 之间的竞态
        Engine::WorkSPtr work;
        {
            std::lock_guard lk(running_work_table_mutex_);
            auto it = running_work_table_.find(w);
            if(it == running_work_table_.end()){
                AGV_LOG_ERROR("No running work:{} exists!", w);
                return;
            }
            work = it->second;
        }
        work->cancelled.store(true);
        // 共享令牌：父子过程与工具都会立即看到取消，无需额外的逐过程中断标志。
        if(work->scope.abort != nullptr){
            work->scope.abort->cancel();
        }
        if(wait_infinite){
            // 工作线程取消自身时，等待自己的 future 会永久阻塞，这里直接跳过。
            if(work->runner_id.load() == std::this_thread::get_id()){
                AGV_LOG_WARN("cancel() called from the work's own thread, skip blocking wait, work:{}", w);
                return;
            }
            work->fut.wait();
        }
    }

    Engine::WaitResult Engine::wait(WkId w, std::chrono::milliseconds timeout)
    {
        Engine::WorkSPtr work;
        {
            std::lock_guard lk(running_work_table_mutex_);
            auto it = running_work_table_.find(w);
            if(it == running_work_table_.end()){
                // 结果表只在完成后登记且不会因查询而消费，可据此区分“已完成”与“从未提交”。
                return completed_results_.find(w) != completed_results_.end() ? WaitResult::kOk : WaitResult::kNotFound;
            }
            work = it->second;
        }
        auto fut_status = work->fut.wait_for(timeout);
        if(fut_status == std::future_status::ready){
            return WaitResult::kOk;
        }
        if(fut_status == std::future_status::timeout){
            return WaitResult::kTimeout;
        }
        return WaitResult::kUnk;
    }

    bool Engine::getResult(WkId w, WorkResult* out) const
    {
        if(out == nullptr){
            return false;
        }
        std::lock_guard lk(running_work_table_mutex_);
        auto it = completed_results_.find(w);
        if(it == completed_results_.end()){
            return false;
        }
        *out = it->second;
        return true;
    }

    void Engine::recordResult(WkId w, const WorkResult& result)
    {
        completed_results_[w] = result;
        while(completed_results_.size() > max_completed_results_){
            const auto oldest = completed_results_.begin();
            AGV_LOG_WARN("Completed result table full, evicting work:{} (use commitWithResult for long-lived results)", oldest->first);
            completed_results_.erase(oldest);
        }
    }

    bool Engine::exist(WkId w) const
    {
        std::lock_guard lk(running_work_table_mutex_);
        return running_work_table_.find(w) != running_work_table_.end();
    }

    bool Engine::startLoop(ProcessPtr p, const LoopOptions& options)
    {
        if(p == nullptr){
            AGV_LOG_ERROR("Null process pointer for loop!");
            return false;
        }
        if(shutting_down_.load(std::memory_order_acquire)){
            return false;
        }
        std::lock_guard lk(loop_mutex_);
        auto it = loop_table_.find(p);
        if(it != loop_table_.end()){
            if(it->second != nullptr && it->second->active.load()){
                AGV_LOG_WARN("Process:{} is already looping", p->iid());
                return false;
            }
            // 上一次循环已自然结束：回收线程后重启。
            if(it->second != nullptr && it->second->worker.joinable()){
                it->second->worker.join();
            }
            loop_table_.erase(it);
        }
        auto session = std::make_shared<LoopSession>();
        session->token = std::make_shared<AbortToken>();
        loop_table_[p] = session;
        const auto token = session->token;
        session->worker = std::thread([this, p, token, options, session](){
            unsigned int cycles = 0;
            while(!token->cancelled()){
                if(options.max_cycles != 0 && cycles >= options.max_cycles){
                    break;
                }
                if(!p->validateExecutionPlanRecursive()){
                    AGV_LOG_ERROR("Dataflow cycle detected in process:{}, stop loop", p->iid());
                    break;
                }
                std::promise<bool> finished;
                auto result = finished.get_future();
                ExecutionScope scope;
                scope.engine = this;
                scope.abort = token;
                const auto work_id = commit(
                    p,
                    [&finished](const WorkResult& work_result){
                        try{
                            finished.set_value(work_result.success);
                        }catch(const std::future_error&){
                        }
                    },
                    &scope);
                bool ok = false;
                if(work_id == kNullId){
                    AGV_LOG_ERROR("Process:{} failed to submit at loop cycle:{}", p->iid(), cycles + 1);
                }else{
                    ok = result.get();
                }
                ++cycles;
                if(!ok){
                    if(options.stop_on_failure){
                        AGV_LOG_ERROR("Process:{} failed at loop cycle:{}, stop loop", p->iid(), cycles);
                        break;
                    }
                    AGV_LOG_WARN("Process:{} failed at loop cycle:{}, continue loop", p->iid(), cycles);
                }
                auto wait_interval = options.interval;
                if(!ok && wait_interval.count() <= 0){
                    wait_interval = kLoopFailureBackoff;
                }
                if(wait_interval.count() > 0 && !token->cancelled()){
                    std::unique_lock lk(session->wait_mutex);
                    session->wait_cv.wait_for(lk, wait_interval, [&token](){ return token->cancelled(); });
                }
            }
            session->active.store(false);
        });
        return true;
    }

    void Engine::stopLoop(ProcessPtr p)
    {
        std::shared_ptr<LoopSession> session;
        bool deferred = false;
        {
            std::lock_guard lk(loop_mutex_);
            auto it = loop_table_.find(p);
            if(it == loop_table_.end()){
                return;
            }
            session = it->second;
            if(session == nullptr){
                return;
            }
            if(session->token != nullptr){
                session->token->cancel();
            }
            session->wait_cv.notify_all();
            if(session->worker.joinable() && session->worker.get_id() == std::this_thread::get_id()){
                // 由循环线程自身触发：不能 join 自己，detach 后交给自然退出。
                session->worker.detach();
                session->active.store(false);
                loop_table_.erase(it);
            }else if(thread_pool_.isWorkerThread()){
                // 由本 Engine 的工作线程/结果回调触发：循环线程可能正在等待本轮工作（甚至当前线程），
                // 此时 join 会互等。只取消并唤醒，由循环线程退出后由后续 stopLoop/startLoop/析构回收。
                deferred = true;
                AGV_LOG_WARN("stopLoop called from an engine worker thread, deferring join, process:{}", p->iid());
            }else{
                loop_table_.erase(it);
            }
        }
        if(session == nullptr || deferred){
            return;
        }
        if(session->worker.joinable()){
            session->worker.join();
        }
        session->active.store(false);
    }

    bool Engine::isLooping(ProcessPtr p)const
    {
        std::lock_guard lk(loop_mutex_);
        auto it = loop_table_.find(p);
        return it != loop_table_.end() && it->second != nullptr && it->second->active.load();
    }

    bool Engine::waitLoop(ProcessPtr p, std::chrono::milliseconds timeout)const
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while(isLooping(p)){
            if(std::chrono::steady_clock::now() >= deadline){
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return true;
    }

    bool Engine::runBatch(const std::vector<std::function<void()>>& tasks)
    {
        if(tasks.empty()){
            return true;
        }
        // 在池线程内等待同池任务会与线程数强耦合：直接顺序执行，语义不变、避免饥饿。
        if(thread_pool_.isWorkerThread()){
            for(const auto& task : tasks){
                try{
                    task();
                }catch(const std::exception& e){
                    AGV_LOG_ERROR("Batch task failed: {}", e.what());
                }catch(...){
                    AGV_LOG_ERROR("Batch task failed with unknown exception");
                }
            }
            return true;
        }
        auto done = std::make_shared<std::latch>(static_cast<std::ptrdiff_t>(tasks.size()));
        bool all_dispatched = true;
        for(const auto& task : tasks){
            const bool accepted = thread_pool_.tryEnqueue(
                [task, done](){
                    try{
                        task();
                    }catch(const std::exception& e){
                        AGV_LOG_ERROR("Batch task failed: {}", e.what());
                    }catch(...){
                        AGV_LOG_ERROR("Batch task failed with unknown exception");
                    }
                    done->count_down();
                }
            );
            if(!accepted){
                // 池已停止：就地执行，保证调用方不会永久阻塞；返回值提示调用方发生了降级。
                all_dispatched = false;
                try{
                    task();
                }catch(const std::exception& e){
                    AGV_LOG_ERROR("Batch task failed: {}", e.what());
                }catch(...){
                    AGV_LOG_ERROR("Batch task failed with unknown exception");
                }
                done->count_down();
            }
        }
        done->wait();
        return all_dispatched;
    }

}
