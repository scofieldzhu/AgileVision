#include "solution.h"
#include "topology_codec.h"
#include <algorithm>
#include <future>
#include "engine.h"
#include "execution_scope.h"
#include "process.h"
#include "serialization_frame.h"
#include "tool_factory.h"
#include "agile_vision/basic/log_service.h"

namespace agv::core {

    Solution::Solution(size_t max_run_thread_number)
        :engine_(std::make_unique<Engine>(max_run_thread_number))
    {
    }

    Solution::~Solution()
    {
        stop();
    }

    ByteBuffer Solution::serializeToBytes() const
    {
        // 兼容门面：编解码实现已移入 TopologyCodec，领域对象不再认识帧格式。
        return TopologyCodec::Write(*this);
    }

    size_t Solution::loadBytes(ConsBytePtr buffer, size_t size)
    {
        return TopologyCodec::Read(buffer, size, *this, nullptr);
    }

    size_t Solution::loadBytes(ConsBytePtr buffer, size_t size, ToolFactory* factory)
    {
        return TopologyCodec::Read(buffer, size, *this, factory);
    }

    void Solution::run()
    {
        runSingle();
    }

    void Solution::run(const RunOptions& options)
    {
        if(options.mode == RunMode::kSingle){
            if(isRunning()){
                AGV_LOG_WARN("Solution is looping; stop it before a single run");
                return;
            }
            runSingle();
            return;
        }
        startLoop(options);
    }

    bool Solution::isRunning() const
    {
        return loop_active_.load(std::memory_order_acquire) != 0;
    }

    void Solution::stop()
    {
        loop_stop_.store(true, std::memory_order_release);
        {
            std::lock_guard lk(loop_mutex_);
            for(auto& token : loop_tokens_){
                if(token != nullptr){
                    token->cancel();
                }
            }
        }
        joinLoopThreads();
    }

    void Solution::runSingle()
    {
        for(auto& process : process_list_){
            if(process == nullptr){
                continue;
            }
            // 与执行计划合并：先递归校验本根过程涉及的子图计划，有环时拒绝且不提交任何工作。
            if(!process->validateExecutionPlanRecursive()){
                AGV_LOG_ERROR("Dataflow cycle detected in process:{}, refuse to run!", process->iid());
                continue;
            }
            // 按值捕获别名，避免根过程先于异步回调析构时悬垂。
            const std::string process_alias = process->alias();
            auto finish_func = [process_alias](const WorkResult& result){
                if(result.success){
                    AGV_LOG_TRACE("Process:{} root run done, work:{}!", process_alias, result.work_id);
                }else{
                    AGV_LOG_ERROR("Process:{} root run failed, work:{}, error:{}!", process_alias, result.work_id, result.error);
                }
            };
            work_ids_[process->iid()] = engine_->commit(process.get(), finish_func);
        }
    }

    void Solution::startLoop(const RunOptions& options)
    {
        joinLoopThreads();
        std::lock_guard lk(loop_mutex_);
        if(loop_active_.load(std::memory_order_acquire) != 0){
            AGV_LOG_WARN("Solution is already looping; ignore the new loop request");
            return;
        }
        loop_stop_.store(false, std::memory_order_release);
        loop_tokens_.clear();
        for(auto& process : process_list_){
            if(process == nullptr){
                continue;
            }
            auto stop_token = std::make_shared<AbortToken>();
            loop_tokens_.push_back(stop_token);
            Process* target = process.get();
            const RunOptions opts = options;
            loop_active_.fetch_add(1, std::memory_order_acq_rel);
            loop_threads_.emplace_back([this, target, stop_token, opts](){
                unsigned int cycles = 0;
                while(!loop_stop_.load(std::memory_order_acquire)){
                    if(opts.max_cycles != 0 && cycles >= opts.max_cycles){
                        break;
                    }
                    if(!target->validateExecutionPlanRecursive()){
                        AGV_LOG_ERROR("Dataflow cycle detected in process:{}, stop loop", target->iid());
                        break;
                    }
                    // 每轮独立令牌：父令牌用于 stop()/cancelAll() 中断当前轮，不污染下一轮。
                    auto iteration = std::make_shared<AbortToken>();
                    iteration->setParent(stop_token);
                    ExecutionScope scope;
                    scope.engine = engine_.get();
                    scope.abort = iteration;
                    // 循环线程不是引擎 worker，可以安全地提交后阻塞等待本轮完成。
                    std::promise<bool> cycle_done;
                    auto cycle_result = cycle_done.get_future();
                    const auto work_id = engine_->commit(
                        target,
                        [&cycle_done](const WorkResult& result){
                            try{
                                cycle_done.set_value(result.success);
                            }catch(const std::future_error&){
                            }
                        },
                        &scope);
                    bool ok = false;
                    if(work_id == kNullId){
                        AGV_LOG_ERROR("Process:{} failed to submit at cycle:{}", target->iid(), cycles + 1);
                    }else{
                        ok = cycle_result.get();
                    }
                    ++cycles;
                    if(!ok){
                        if(opts.stop_on_failure){
                            AGV_LOG_ERROR("Process:{} failed at cycle:{}, stop loop", target->iid(), cycles);
                            break;
                        }
                        AGV_LOG_WARN("Process:{} failed at cycle:{}, continue loop", target->iid(), cycles);
                    }
                    if(opts.interval.count() > 0 && !loop_stop_.load(std::memory_order_acquire)){
                        std::this_thread::sleep_for(opts.interval);
                    }
                }
                loop_active_.fetch_sub(1, std::memory_order_acq_rel);
            });
        }
        if(loop_threads_.empty()){
            AGV_LOG_WARN("Solution has no process to run in loop mode");
        }
    }

    void Solution::joinLoopThreads()
    {
        std::vector<std::thread> threads;
        {
            std::lock_guard lk(loop_mutex_);
            threads.swap(loop_threads_);
        }
        for(auto& worker : threads){
            if(!worker.joinable()){
                continue;
            }
            if(worker.get_id() == std::this_thread::get_id()){
                // 由循环线程自身触发 stop()：不能 join 自己，交给后续 stop()/析构回收。
                worker.detach();
                continue;
            }
            worker.join();
        }
    }

    bool Solution::waitAll(std::chrono::milliseconds timeout)
    {
        using Clock = std::chrono::steady_clock;
        const auto deadline = Clock::now() + timeout;
        bool all_done = true;
        // 循环模式：等待循环自然结束（达到 max_cycles）或被 stop() 停止。
        while(loop_active_.load(std::memory_order_acquire) != 0){
            if(Clock::now() >= deadline){
                all_done = false;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        for(auto& process : process_list_){
            if(process == nullptr){
                continue;
            }
            const auto it = work_ids_.find(process->iid());
            if(it == work_ids_.end() || it->second == kNullId){
                continue;
            }
            const auto wid = it->second;
            const auto remain = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
            const auto status = engine_->wait(wid, remain < std::chrono::milliseconds(0) ? std::chrono::milliseconds(0) : remain);
            if(status != Engine::WaitResult::kOk){
                AGV_LOG_WARN("Wait work:{} of process:{} failed with status:{}", wid, process->iid(), static_cast<int>(status));
                all_done = false;
            }
        }
        return all_done;
    }

    void Solution::cancelAll(bool wait_infinite)
    {
        // 循环模式先停循环并中断当前轮；随后取消单次模式提交过的工作。
        stop();
        for(auto& process : process_list_){
            if(process == nullptr){
                continue;
            }
            const auto it = work_ids_.find(process->iid());
            if(it == work_ids_.end() || it->second == kNullId){
                continue;
            }
            engine_->cancel(it->second, wait_infinite);
        }
    }

    bool Solution::getWorkResult(const std::string& iid, WorkResult* out) const
    {
        if(out == nullptr || findProcess(iid) == nullptr){
            return false;
        }
        const auto it = work_ids_.find(iid);
        if(it == work_ids_.end() || it->second == kNullId){
            return false;
        }
        return engine_->getResult(it->second, out);
    }

    Process* Solution::createProcess(const std::string &iid)
    {
        if(findProcess(iid)){
            AGV_LOG_WARN("Process with iid:{} already exists!", iid);
            return nullptr;
        }
        process_list_.push_back(std::make_unique<Process>(iid));
        return process_list_.back().get();
    }

    ConstProcessPtr Solution::findProcess(const std::string& iid) const
    {
        auto it = std::find_if(process_list_.begin(), process_list_.end(), [&iid](const auto& item){
            return item != nullptr && item->iid() == iid;
        });
        return it != process_list_.end() ? it->get() : nullptr;
    }

    void Solution::removeProcess(const std::string &iid)
    {
        process_list_.erase(
            std::remove_if(process_list_.begin(), process_list_.end(), [&iid](const auto& item){
                return item != nullptr && item->iid() == iid;
            }),
            process_list_.end()
        );
    }

    void Solution::removeProcess(const_iterator pos)
    {
        process_list_.erase(pos);
    }

    void Solution::removeAll()
    {
        process_list_.clear();
    }

}
