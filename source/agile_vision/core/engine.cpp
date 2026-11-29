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
#include <latch>
#include "process.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/basic/dbg_tracker.h"

namespace agv::core {

    Engine::Engine(size_t max_thread_number)
        :thread_pool_(max_thread_number)
    {
        assert(max_thread_number); // 1 at least!
    }

    Engine::~Engine()
    {
    }

    struct RunThreadTask
    {
        void operator()()
        {
            _AUTO_FUNC_TRACK_
            // 先在锁内取出 Work 副本，后续通过副本访问，避免并发查表与 erase 竞争
            Engine::WorkSPtr work;
            {
                std::lock_guard lk(this_engine->running_work_table_mutex_);
                auto it = this_engine->running_work_table_.find(wk_id);
                if(it == this_engine->running_work_table_.end()){
                    return;
                }
                work = it->second;
            }
            using Clock = std::chrono::steady_clock;
            const auto started = Clock::now();
            WorkResult result;
            result.work_id = wk_id;
            // 任务异常不得逸出线程池工作线程，否则触发 terminate 且 promise 永不满足
            try
            {
                work->process->runContext().engine = this_engine;
                // 工作号也写回上下文：工具内可据此 cancel/wait 自身所属的工作。
                work->process->runContext().work_id = wk_id;
                work->runner_id.store(std::this_thread::get_id());
                if(work->scope != nullptr){
                    work->scope->engine = this_engine;
                    work->scope->root_work_id = wk_id;
                    if(work->scope->abort == nullptr){
                        work->scope->abort = std::make_shared<AbortToken>();
                    }
                    result.success = work->process->run(*work->scope);
                }else{
                    result.success = work->process->run();
                }
            }
            catch(const std::exception& e)
            {
                result.error = e.what();
                AGV_LOG_ERROR("Async process run failed, work id:{}, error:{}", wk_id, result.error);
            }
            catch(...)
            {
                result.error = "unknown exception";
                AGV_LOG_ERROR("Async process run failed with unknown exception, work id:{}", wk_id);
            }
            result.cancelled = work->cancelled.load() || (work->scope != nullptr && work->scope->isCancelled());
            result.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started);
            // 先满足 promise 再执行回调，避免回调内调用 wait() 时等待自身而死锁
            try
            {
                work->prm.set_value(result);
            }
            catch(const std::future_error&)
            {
            }
            // 回调异常同样不得中断结果登记与工作表清理
            try
            {
                if(work->result_callback){
                    work->result_callback(result);
                }else if(work->finish_callback){
                    work->finish_callback(wk_id);
                }
            }
            catch(const std::exception& e)
            {
                AGV_LOG_ERROR("Async work callback failed, work id:{}, error:{}", wk_id, e.what());
            }
            catch(...)
            {
                AGV_LOG_ERROR("Async work callback failed with unknown exception, work id:{}", wk_id);
            }
            std::lock_guard lk(this_engine->running_work_table_mutex_);
            this_engine->recordResult(wk_id, result);
            this_engine->running_work_table_.erase(wk_id);
        }
        Engine* this_engine = nullptr;
        WkId wk_id = kNullId;
    };

    WkId Engine::get(ProcessPtr proc) const
    {
        if(proc){
            std::lock_guard lk(running_work_table_mutex_);
            auto it = std::find_if(running_work_table_.begin(), 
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

    WkId Engine::commit(ProcessPtr p, FinishCallback cb)
    {
        // 旧签名适配为结果回调，保持既有调用方无需改动。
        if(!cb){
            return commit(p, ResultCallback());
        }
        return commit(p, [cb](const WorkResult& result){ cb(result.work_id); });
    }

    WkId Engine::commit(ProcessPtr p, ResultCallback cb)
    {
        if(p == nullptr){
            AGV_LOG_ERROR("Null process pointer!");
            return kNullId;
        }
        auto work = std::make_shared<Work>();
        work->process = p;
        work->result_callback = cb;
        work->fut = work->prm.get_future();
        std::lock_guard lk(running_work_table_mutex_);
        // 检查与插入在同一临界区内完成，避免重复提交与 id 生成竞态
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
        const auto new_wid = work_id_seed_.next();
        work->scope = std::make_shared<ExecutionScope>();
        work->scope->engine = this;
        work->scope->root_work_id = new_wid;
        work->scope->abort = std::make_shared<AbortToken>();
        // 在某个执行作用域内提交的异步子工作，挂到父令牌上：父取消 → 子取消，子取消不影响父。
        if(auto* current = CurrentExecutionScope(); current != nullptr && current->abort != nullptr){
            work->scope->abort->setParent(current->abort);
        }
        running_work_table_.insert({new_wid, work});
        //push to thread pool!
        RunThreadTask rtt{this, new_wid};
        agv::ThreadPool::task_func task_func = rtt;
        // 池正在停止时入队会被丢弃：回滚工作表，避免调用方永远等不到结果。
        if(!thread_pool_.tryEnqueue(std::move(task_func))){
            running_work_table_.erase(new_wid);
            AGV_LOG_ERROR("Submit work:{} failed, thread pool is stopping", new_wid);
            return kNullId;
        }
        return new_wid;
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
        work->process->setInterrupt(true);
        // 共享令牌：父子过程与工具都会立即看到取消（不再只置根过程的 interrupt_）。
        if(work->scope != nullptr && work->scope->abort != nullptr){
            work->scope->abort->cancel();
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
        while(completed_results_.size() > kMaxCompletedResults){
            completed_results_.erase(completed_results_.begin());
        }
    }

    bool Engine::exist(WkId w) const
    {
        std::lock_guard lk(running_work_table_mutex_);
        return running_work_table_.find(w) != running_work_table_.end();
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
        for(const auto& task : tasks){
            const bool accepted = thread_pool_.tryEnqueue([task, done](){
                try{
                    task();
                }catch(const std::exception& e){
                    AGV_LOG_ERROR("Batch task failed: {}", e.what());
                }catch(...){
                    AGV_LOG_ERROR("Batch task failed with unknown exception");
                }
                done->count_down();
            });
            if(!accepted){
                // 池已停止：就地执行，保证调用方不会永久阻塞。
                task();
                done->count_down();
            }
        }
        done->wait();
        return true;
    }

    bool Engine::syncRunProcess(ProcessPtr p)
    {
        if(p == nullptr){
            AGV_LOG_ERROR("Null process pointer!");
            return false;
        }
        if(get(p) != kNullId){
            AGV_LOG_ERROR("This process:{} is in running state!", p->alias());
            return false;
        }
        p->runContext().work_id = kNullId;
        p->runContext().async_run = false;
        // 同步执行同样要注入 engine：子过程内的工具可能再次提交异步任务。
        p->runContext().engine = this;
        // 若当前线程已在某个 scope 内（工具同步拉起子过程），直接复用父 scope：
        // 子过程因此继承同一个取消令牌与截止时间，不需要再逐层传参。
        if(auto* current = CurrentExecutionScope(); current != nullptr){
            return p->run(*current);
        }
        ExecutionScope scope;
        scope.engine = this;
        scope.abort = std::make_shared<AbortToken>();
        return p->run(scope);
    }

}
