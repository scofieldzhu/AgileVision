/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: solution.cpp  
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

#include "solution.h"
#include "topology_codec.h"
#include <ranges>
#include "procedure.h"
#include "engine.h"
#include "tool_factory.h"
#include "serialization_frame.h"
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
        for(auto& p : procedure_list_){
            if(p->activeRun()){
                work_ids_[p->iid()] = p->run(*engine_, async_run);
            }
        }
    }

    bool Solution::waitAll(std::chrono::milliseconds timeout)
    {
        using Clock = std::chrono::steady_clock;
        const auto deadline = Clock::now() + timeout;
        bool all_done = true;
        for(auto& p : procedure_list_){
            if(!p->activeRun()){
                continue;
            }
            const auto it = work_ids_.find(p->iid());
            if(it == work_ids_.end() || it->second == kNullId){
                continue;
            }
            const auto wid = it->second;
            const auto remain = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
            const auto status = engine_->wait(wid, remain < std::chrono::milliseconds(0) ? std::chrono::milliseconds(0) : remain);
            if(status != Engine::WaitResult::kOk){
                AGV_LOG_WARN("Wait work:{} of procedure:{} failed with status:{}", wid, p->iid(), static_cast<int>(status));
                all_done = false;
            }
        }
        return all_done;
    }

    void Solution::cancelAll(bool wait_infinite)
    {
        for(auto& p : procedure_list_){
            if(!p->activeRun()){
                continue;
            }
            const auto it = work_ids_.find(p->iid());
            if(it == work_ids_.end() || it->second == kNullId){
                continue;
            }
            engine_->cancel(it->second, wait_infinite);
        }
    }

    bool Solution::getWorkResult(const std::string& iid, WorkResult* out) const
    {
        if(out == nullptr || findProcedure(iid) == nullptr){
            return false;
        }
        const auto it = work_ids_.find(iid);
        if(it == work_ids_.end() || it->second == kNullId){
            return false;
        }
        return engine_->getResult(it->second, out);
    }

    Procedure *Solution::createProcedure(const std::string &iid)
    {
        if(findProcedure(iid)){
            AGV_LOG_WARN("Procedure with iid:{} already exists!", iid);
            return nullptr;
        }
        auto procedure = std::make_unique<Procedure>(iid);
        procedure_list_.push_back(std::move(procedure));
        return procedure_list_.back().get();
    }

    ConstProcedurePtr Solution::findProcedure(const std::string& iid) const
    {
        auto it = std::find_if(procedure_list_.begin(), procedure_list_.end(), [&iid](auto& it){
            return (*it).iid() == iid;
        });
        return it != procedure_list_.end() ? (*it).get() : nullptr;
    }

    void Solution::removeProcedure(const std::string &iid)
    {
        procedure_list_.erase(
            std::remove_if(procedure_list_.begin(), procedure_list_.end(), [&iid](auto& it){
                return (*it).iid() == iid;
            }),
            procedure_list_.end()
        );
    }

    void Solution::removeProcedure(const_iterator pos)
    {
        procedure_list_.erase(pos);
    }

    void Solution::removeAll()
    {
        procedure_list_.clear();
    }

}
