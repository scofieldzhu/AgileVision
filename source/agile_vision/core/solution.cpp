#include "solution.h"
#include "topology_codec.h"
#include <algorithm>
#include "engine.h"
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
        run(true);
    }

    void Solution::run(bool async_run)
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
            if(async_run){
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
            }else{
                if(!engine_->syncRunProcess(process.get())){
                    AGV_LOG_ERROR("Engine syncRunProcess root process:{} failed!", process->iid());
                }
                work_ids_[process->iid()] = kNullId;
            }
        }
    }

    bool Solution::waitAll(std::chrono::milliseconds timeout)
    {
        using Clock = std::chrono::steady_clock;
        const auto deadline = Clock::now() + timeout;
        bool all_done = true;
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
