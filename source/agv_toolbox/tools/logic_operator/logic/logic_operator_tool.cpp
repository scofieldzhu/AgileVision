/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: logic_operator_tool.cpp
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

#include "logic_operator_tool.h"
#include <optional>
#include <string>
#include <vector>
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/execution_scope.h"

namespace agv::toolbox::logic_operator {

    using namespace agv::core;

    namespace
    {
        bool IsSupportedOperation(const String& id)
        {
            return id == kOpAnd || id == kOpOr || id == kOpNot || id == kOpNand || id == kOpNor;
        }

        /// @brief 写入前校验：非法运算类型与越界行数直接拒绝，属性保持原值。
        bool ValidatePropertyValue(const PinKey& key, const PropertyValue& value, const String& tool_name)
        {
            const auto reject = [&key, &tool_name](const String& reason){
                AGV_LOG_WARN("Property:{} rejected, tool:{}: {}", key, tool_name, reason);
                return false;
            };
            if(key == kOperation){
                if(value.type != DataType::kString || !IsSupportedOperation(value.string_value)){
                    return reject("unsupported operation id");
                }
                return true;
            }
            if(key == kDataCount){
                if(value.type != DataType::kInt || value.int_value < 1 || value.int_value > kMaxDataCount){
                    return reject("data count must be an integer in [1, 6]");
                }
                return true;
            }
            return true;
        }
    }

    LogicOperatorTool::LogicOperatorTool(const std::string& iid)
        : Tool(iid)
    {
        // 每行数据一组可选输入：DataN(Bool) 接收检测判定，ValueN(Int) 接收非零判定；未绑定不参与兼容校验。
        std::vector<PinDecl> input_decls;
        input_decls.reserve(static_cast<size_t>(kMaxDataCount) * 2);
        for(int i = 0; i < kMaxDataCount; ++i){
            input_decls.push_back({kDataPinKeys[i], DataSpec::SingleBool(), String("Data ") + std::to_string(i + 1), true});
        }
        for(int i = 0; i < kMaxDataCount; ++i){
            input_decls.push_back({kValuePinKeys[i], DataSpec::SingleInt(), String("Value ") + std::to_string(i + 1), true});
        }
        declareSinkPins(input_decls);
        declareSourcePins({
            {kResult, DataSpec::SingleBool(), "Result"},
            {kResultString, DataSpec::SingleString(), "Result string"},
            {kModuleStatus, DataSpec::SingleInt(), "Module status"},
        });
        declareProperty(kOperation, DataSpec::SingleString(), "Operation", String(kOpAnd));
        declareProperty(kDataCount, DataSpec::SingleInt(), "Data count", kDefaultDataCount);
        declareProperty(kContinuous, DataSpec::SingleBool(), "Continuous execution", false);
        // 画布布局：与 StudioTool 保持一致，便于宿主在画布上定位节点。
        declareProperty("ui.x", DataSpec::SingleInt(), "Canvas X", 0);
        declareProperty("ui.y", DataSpec::SingleInt(), "Canvas Y", 0);
        declareProperty("ui.title", DataSpec::SingleString(), "Canvas Title", String());
        setPropertyValidator([this](const PinKey& key, const PropertyValue& value){
            return ValidatePropertyValue(key, value, nameCopy());
        });
    }

    LogicOperatorTool::~LogicOperatorTool()
    {
    }

    std::string LogicOperatorTool::getClsGuid() const
    {
        return kClsId;
    }

    bool LogicOperatorTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        if(scope.isCancelled()){
            return false;
        }
        SourcePin* result_pin = getSourcePin(kResult);
        SourcePin* string_pin = getSourcePin(kResultString);
        SourcePin* status_pin = getSourcePin(kModuleStatus);
        if(result_pin == nullptr || string_pin == nullptr || status_pin == nullptr){
            AGV_LOG_ERROR("Logic tool:{} lost output pins", nameCopy());
            return false;
        }
        const String operation = propertyString(kOperation).value_or(String(kOpAnd));
        if(!IsSupportedOperation(operation)){
            AGV_LOG_ERROR("Logic tool:{} has unsupported operation:{}", nameCopy(), operation);
            return false;
        }
        const int count = propertyInt(kDataCount).value_or(kDefaultDataCount);
        const bool is_not = operation == kOpNot;
        const bool count_valid = is_not ? (count == 1) : (count >= kMinDataCount && count <= kMaxDataCount);
        if(!count_valid){
            AGV_LOG_ERROR("Logic tool:{} data count:{} is invalid for operation:{}", nameCopy(), count, operation);
            return false;
        }
        bool values[kMaxDataCount] = {};
        for(int i = 0; i < count; ++i){
            String reason;
            if(!readRowValue(i, &values[i], &reason)){
                // 存在未订阅/无值的行时无法给出可信判定：本次执行失败，不写入旧结果。
                AGV_LOG_WARN("Logic tool:{} row:{} cannot be evaluated: {}", nameCopy(), i + 1, reason);
                return false;
            }
        }
        bool all_true = true;
        bool any_true = false;
        for(int i = 0; i < count; ++i){
            all_true = all_true && values[i];
            any_true = any_true || values[i];
        }
        bool result = false;
        if(operation == kOpAnd){
            result = all_true;
        }else if(operation == kOpOr){
            result = any_true;
        }else if(operation == kOpNot){
            result = !values[0];
        }else if(operation == kOpNand){
            result = !all_true;
        }else{
            result = !any_true;
        }
        result_pin->mutableDataBuffer().setBoolValue(result);
        string_pin->mutableDataBuffer().setStringValue(result ? "OK" : "NG");
        status_pin->mutableDataBuffer().setIntValue(result ? 1 : 0);
        AGV_LOG_DEBUG("Logic tool:{} operation:{} count:{} produced:{}", nameCopy(), operation, count, result ? "OK" : "NG");
        return true;
    }

    bool LogicOperatorTool::readRowValue(int index, bool* value, std::string* reason) const
    {
        if(index < 0 || index >= kMaxDataCount){
            *reason = "row index out of range";
            return false;
        }
        const SinkPin* bool_pin = getSinkPin(kDataPinKeys[index]);
        const SinkPin* int_pin = getSinkPin(kValuePinKeys[index]);
        if(bool_pin == nullptr || int_pin == nullptr){
            *reason = "input pin is missing";
            return false;
        }
        if(bool_pin->source() != nullptr){
            const std::optional<bool> bool_value = bool_pin->dataBuffer().getBoolValue(0);
            if(!bool_value.has_value()){
                *reason = "upstream bool value is empty";
                return false;
            }
            *value = bool_value.value();
            return true;
        }
        if(int_pin->source() != nullptr){
            const std::optional<int> int_value = int_pin->dataBuffer().getIntValue(0);
            if(!int_value.has_value()){
                *reason = "upstream int value is empty";
                return false;
            }
            *value = int_value.value() != 0;
            return true;
        }
        *reason = "no upstream output subscribed";
        return false;
    }

    void LogicOperatorTool::setOperation(const agv::String& value)
    {
        setPropertyString(kOperation, value);
    }

    agv::String LogicOperatorTool::operation() const
    {
        return propertyString(kOperation).value_or(agv::String(kOpAnd));
    }

    void LogicOperatorTool::setDataCount(int value)
    {
        setPropertyInt(kDataCount, value);
    }

    int LogicOperatorTool::dataCount() const
    {
        return propertyInt(kDataCount).value_or(kDefaultDataCount);
    }

    void LogicOperatorTool::setContinuous(bool value)
    {
        setPropertyBool(kContinuous, value);
    }

    bool LogicOperatorTool::continuous() const
    {
        return propertyBool(kContinuous).value_or(false);
    }

    LogicOperatorToolInterface* AsLogicOperatorToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<LogicOperatorToolInterface*>(tool);
    }

}
