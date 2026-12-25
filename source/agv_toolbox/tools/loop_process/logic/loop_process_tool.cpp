/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: loop_process_tool.cpp  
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

#include "loop_process_tool.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/execution_scope.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/process_run_control.h"

namespace agv::toolbox::loop_process {

    using namespace agv::core;

    LoopProcessTool::LoopProcessTool(const std::string& iid)
        : Tool(iid)
    {
        declareSinkPins({{kWhileCondition, DataSpec::SingleInt(), "While condition", true}});
        declareSourcePins({{kIterationIndex, DataSpec::SingleInt(), "Iteration index"}});
        declareProperty(kMaxIterations, DataSpec::SingleInt(), "Max iterations", 100);
        declareProperty(kProcessIID, DataSpec::SingleString(), "Child process iid");
    }

    LoopProcessTool::~LoopProcessTool()
    {
    }

    std::string LoopProcessTool::getClsGuid() const
    {
        return kClsId;
    }

    bool LoopProcessTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        auto* host = hostProcess();
        const auto body_iid = propertyString(kProcessIID).value_or(String());
        if(host == nullptr || body_iid.empty()){
            AGV_LOG_ERROR("Loop tool:{} has no child process iid configured", nameCopy());
            return false;
        }
        auto* body = host->findChild(body_iid, false);
        if(body == nullptr){
            AGV_LOG_ERROR("Loop tool:{} cannot find child process:{}", nameCopy(), body_iid);
            return false;
        }
        const int max_iterations = propertyInt(kMaxIterations).value_or(0);
        int iterations = 0;
        for(int i = 0; i < max_iterations; ++i){
            if(scope.isCancelled() || scope.isExpired()){
                break;
            }
            const auto* condition_pin = getSinkPin(kWhileCondition);
            if(condition_pin != nullptr && condition_pin->source() != nullptr){
                const auto condition = condition_pin->dataBuffer().getIntValue(0);
                if(!condition.has_value() || condition.value() == 0){
                    break;
                }
            }
            // 每次迭代一份独立的循环控制：嵌套循环里的 Break 只影响内层。
            ExecutionScope iteration_scope = scope;
            iteration_scope.loop = std::make_shared<LoopControl>();
            if(!process_run_control::RunChildInline(body, iteration_scope)){
                AGV_LOG_ERROR("Loop tool:{} body failed at iteration:{}", nameCopy(), iterations);
                return false;
            }
            ++iterations;
            if(iteration_scope.loop->breakRequested()){
                break;
            }
        }
        auto* out_pin = getSourcePin(kIterationIndex);
        if(out_pin == nullptr){
            AGV_LOG_ERROR("Loop tool:{} lost output pin:{}", nameCopy(), kIterationIndex);
            return false;
        }
        out_pin->mutableDataBuffer().setIntValue(iterations);
        return true;
    }

    void LoopProcessTool::setMaxIterations(int value)
    {
        setPropertyInt(kMaxIterations, value);
    }

    int LoopProcessTool::maxIterations() const
    {
        return propertyInt(kMaxIterations).value_or(0);
    }

    void LoopProcessTool::setProcessIid(const std::string& value)
    {
        setPropertyString(kProcessIID, value);
    }

    std::string LoopProcessTool::processIid() const
    {
        return propertyString(kProcessIID).value_or(std::string());
    }

    LoopProcessToolInterface* AsLoopProcessToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<LoopProcessToolInterface*>(tool);
    }

}
