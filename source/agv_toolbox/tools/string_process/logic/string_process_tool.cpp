/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: string_process_tool.cpp  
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

#include "string_process_tool.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/process_run_control.h"
#include "agile_vision/basic/log_service.h"

namespace agv::toolbox::string_process {
    using namespace agv::core;

    StringProcessTool::StringProcessTool(const std::string& iid)
        :Tool(iid)
    {
        declareSinkPins({{kReferenceString, DataSpec::SingleString(), "Reference string"}});
        declareProperty(kProcessIIDList, DataSpec::DynamicArray(DataType::kString));
        declareProperty(kTriggerStringList, DataSpec::DynamicArray(DataType::kString));
        declareProperty(kTriggerModeList, DataSpec::DynamicArray(DataType::kInt));
    }

    StringProcessTool::~StringProcessTool()
    {
    }

    std::string StringProcessTool::getClsGuid() const
    {
        return kClsId;
    }

    bool StringProcessTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        // 子过程经 process_run_control 执行，作用域由当前执行线程继承（与本 scope 相同）。
        (void)scope;
        const auto* reference_pin = getSinkPin(kReferenceString);
        if(reference_pin == nullptr || reference_pin->source() == nullptr){
            AGV_LOG_ERROR("No source bound at sink pin:ReferenceString");
            return false;
        }
        const auto process_iid_list = propertyStrings(kProcessIIDList);
        const auto trigger_string_list = propertyStrings(kTriggerStringList);
        const size_t trigger_mode_size = propertySize(kTriggerModeList);
        if(process_iid_list.size() != trigger_string_list.size() || trigger_string_list.size() != trigger_mode_size){
            AGV_LOG_ERROR("The sizes of process iid list, trigger string list and trigger mode list are not equal:[{},{},{}]!",
                process_iid_list.size(), trigger_string_list.size(), trigger_mode_size);
            return false;
        }
        const char* trigger_value = reference_pin->dataBuffer().getStringValue();
        const String cur_trigger_string = trigger_value != nullptr ? trigger_value : "";
        for(size_t i = 0; i < trigger_string_list.size(); ++i){
            const String& cur_string = trigger_string_list[i];
            if(cur_string == cur_trigger_string){
                const std::string process_iid = process_iid_list[i];
                const int trigger_mode = propertyInt(kTriggerModeList, i).value_or(0);
                auto process = hostProcess()->findChild(process_iid, false);
                if(process == nullptr){
                    AGV_LOG_ERROR("No process object exists with iid:{}", process_iid);
                    return false;
                }
                auto host = hostProcess();
                if(trigger_mode){ // sync mode
                    if(!process_run_control::RunChildInline(process, scope)){
                        AGV_LOG_ERROR("Sync run process:{} failed!", process->alias());
                        return false;
                    }
                }else{ // async mode
                    // work_id 由 process_run_control 写回子过程自身的上下文，不再写入副本。
                    if(process_run_control::RunAsync(process, scope) == kNullId){
                        AGV_LOG_ERROR("Commit process:{} work failed!", process->alias());
                        return false;
                    }
                }
                return true;
            }
        }
        AGV_LOG_ERROR("No trigger string matched with input string:{}", cur_trigger_string);
        return false;
    }

    void StringProcessTool::setProcessIidList(const agv::MultiStrings& value)
    {
        setPropertyStrings(kProcessIIDList, value);
    }

    agv::MultiStrings StringProcessTool::processIidList() const
    {
        return propertyStrings(kProcessIIDList);
    }

    void StringProcessTool::setTriggerStringList(const agv::MultiStrings& value)
    {
        setPropertyStrings(kTriggerStringList, value);
    }

    agv::MultiStrings StringProcessTool::triggerStringList() const
    {
        return propertyStrings(kTriggerStringList);
    }

    StringProcessToolInterface* AsStringProcessToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<StringProcessToolInterface*>(tool);
    }

}

