/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: condition_process_tool.cpp
 *   Copyright (c) 2026 scofieldzhu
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
#include "condition_process_tool.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/execution_scope.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/process_run_control.h"

namespace agv::toolbox::condition_process {

    using namespace agv::core;

    ConditionProcessTool::ConditionProcessTool(const std::string& iid)
        : Tool(iid)
    {
        declareSinkPins({{kCondition, DataSpec::SingleInt(), "Condition"}});
        declareProperty(kThenProcessIID, DataSpec::SingleString(), "Then child process iid");
        declareProperty(kElseProcessIID, DataSpec::SingleString(), "Else child process iid");
    }

    ConditionProcessTool::~ConditionProcessTool()
    {
    }

    std::string ConditionProcessTool::getClsGuid() const
    {
        return kClsId;
    }

    bool ConditionProcessTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        const auto* condition_pin = getSinkPin(kCondition);
        if(condition_pin == nullptr || condition_pin->source() == nullptr){
            AGV_LOG_ERROR("Condition tool:{} has no bound Condition pin", nameCopy());
            return false;
        }
        const auto condition = condition_pin->dataBuffer().getIntValue(0);
        if(!condition.has_value()){
            AGV_LOG_ERROR("Condition tool:{} reads an empty condition value", nameCopy());
            return false;
        }
        const bool take_then = condition.value() != 0;
        auto* host = hostProcess();
        ProcessPtr target = nullptr;
        if(host != nullptr){
            String iid;
            if(take_then){
                iid = propertyString(kThenProcessIID).value_or(String());
            }else{
                iid = propertyString(kElseProcessIID).value_or(String());
            }
            target = iid.empty() ? nullptr : host->findChild(iid, false);
        }
        if(target == nullptr){
            if(take_then){
                AGV_LOG_ERROR("Condition tool:{} is true but has no Then process", nameCopy());
                return false;
            }
            // 条件为假且没有 Else：视为跳过，不算失败。
            return true;
        }
        return process_run_control::RunChildInline(target, scope);
    }

    void ConditionProcessTool::setThenProcessIid(const std::string& value)
    {
        setPropertyString(kThenProcessIID, value);
    }

    std::string ConditionProcessTool::thenProcessIid() const
    {
        return propertyString(kThenProcessIID).value_or(std::string());
    }

    void ConditionProcessTool::setElseProcessIid(const std::string& value)
    {
        setPropertyString(kElseProcessIID, value);
    }

    std::string ConditionProcessTool::elseProcessIid() const
    {
        return propertyString(kElseProcessIID).value_or(std::string());
    }

    ConditionProcessToolInterface* AsConditionProcessToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<ConditionProcessToolInterface*>(tool);
    }

}
