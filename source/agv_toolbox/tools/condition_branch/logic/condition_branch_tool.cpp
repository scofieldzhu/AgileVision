/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: condition_branch_tool.cpp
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

#include "condition_branch_tool.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/execution_scope.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/process_run_control.h"

namespace agv::toolbox::condition_branch {

    using namespace agv::core;

    ConditionBranchTool::ConditionBranchTool(const std::string& iid)
        : Tool(iid)
    {
        declareSinkPins({{kBranchSelector, DataSpec::SingleInt(), "Branch selector"}});
        declareProperty(kConditionBranchIIDList, DataSpec::DynamicArray(DataType::kString), "Condition branch child process iid list");
    }

    ConditionBranchTool::~ConditionBranchTool()
    {
    }

    std::string ConditionBranchTool::getClsGuid() const
    {
        return kClsId;
    }

    bool ConditionBranchTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        const auto* selector_pin = getSinkPin(kBranchSelector);
        if(selector_pin == nullptr || selector_pin->source() == nullptr){
            AGV_LOG_ERROR("Condition branch tool:{} has no bound BranchSelector pin", nameCopy());
            return false;
        }
        const auto selector = selector_pin->dataBuffer().getIntValue(0);
        if(!selector.has_value()){
            AGV_LOG_ERROR("Condition branch tool:{} reads an empty branch selector", nameCopy());
            return false;
        }
        const auto branch_iids = propertyStrings(kConditionBranchIIDList);
        const int index = selector.value();
        if(index < 0 || static_cast<size_t>(index) >= branch_iids.size()){
            AGV_LOG_ERROR("Condition branch tool:{} selector:{} is out of range [0,{})", nameCopy(), index, branch_iids.size());
            return false;
        }
        const String& branch_iid = branch_iids[static_cast<size_t>(index)];
        auto* host = hostProcess();
        auto* target = (host == nullptr || branch_iid.empty()) ? nullptr : host->findChild(branch_iid, false);
        if(target == nullptr){
            AGV_LOG_ERROR("Condition branch tool:{} cannot find child process:{}", nameCopy(), branch_iid);
            return false;
        }
        return process_run_control::RunChildInline(target, scope);
    }

    void ConditionBranchTool::setConditionBranchIidList(const agv::MultiStrings& value)
    {
        setPropertyStrings(kConditionBranchIIDList, value);
    }

    agv::MultiStrings ConditionBranchTool::conditionBranchIidList() const
    {
        return propertyStrings(kConditionBranchIIDList);
    }

    ConditionBranchToolInterface* AsConditionBranchToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<ConditionBranchToolInterface*>(tool);
    }

}
