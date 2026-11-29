/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: procedure.cpp  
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

#include "procedure.h"
#include "topology_codec.h"
#include "engine.h"
#include "tool_factory.h"
#include "relationship_network.h"
#include "serialization_frame.h"
#include "agile_vision/geometry/geometry.h"
#include "agile_vision/basic/log_service.h"

using namespace agv;

namespace agv::core {

    Procedure::Procedure(const std::string &iid)
        : iid_(iid),
          root_(std::make_shared<Process>(iid)) // same iid with procedure's
    {
    }

    Procedure::~Procedure()
    {
    }

    ByteBuffer Procedure::serializeToBytes() const
    {
        return TopologyCodec::Write(*this);
    }

    size_t Procedure::loadBytes(ConsBytePtr buffer, size_t size)
    {
        return TopologyCodec::Read(buffer, size, *this, nullptr);
    }

    size_t Procedure::loadBytes(ConsBytePtr buffer, size_t size, ToolFactory* factory)
    {
        return TopologyCodec::Read(buffer, size, *this, factory);
    }

    void Procedure::setAlias(const String &str)
    {
        alias_ = str;
    }

    bool Procedure::checkDataflowCycle() const
    {
        RelationshipNetwork network;
        network.buildFrom(root_.get());
        return network.checkCycle();
    }

    void Procedure::run()
    {
        // 与执行计划合并：一次性递归校验本流程涉及的所有过程计划，有环时拒绝且不提交任何工作。
        if(!root_->validateExecutionPlanRecursive()){
            AGV_LOG_ERROR("Dataflow cycle detected in procedure:{}, refuse to run!", alias_);
            return;
        }
        if(run_context_.engine ==  nullptr){
            AGV_LOG_ERROR("No engine object attached!");
            return;
        }
        auto cur_engine = run_context_.engine;
        if(run_context_.async_run){
            // 按值捕获别名，避免 Procedure 先于异步回调析构时 this 悬垂。
            const std::string proc_alias = alias_;
            auto finish_func = [proc_alias](const WorkResult& result){
                if(result.success){
                    AGV_LOG_TRACE("Procedure:{} root run done, work:{}!", proc_alias, result.work_id);
                }else{
                    AGV_LOG_ERROR("Procedure:{} root run failed, work:{}, error:{}!", proc_alias, result.work_id, result.error);
                }
            };
            run_context_.work_id = cur_engine->commit(root_.get(), finish_func);
            if(run_context_.work_id == kNullId){
                AGV_LOG_ERROR("Engine commit root process:{} work failed!", root_->iid());
            }
        }else{
            if(!cur_engine->syncRunProcess(root_.get())){
                AGV_LOG_ERROR("Engine syncRunProcess root process:{} work failed!", root_->iid());
            }
        }
    }

    void Procedure::setActiveRun(bool s)
    {
        active_run_ = s;
    }

}
