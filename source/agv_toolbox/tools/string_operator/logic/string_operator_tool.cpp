/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: string_operator_tool.cpp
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

#include "string_operator_tool.h"
#include <algorithm>
#include <optional>
#include <vector>
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/execution_scope.h"

namespace agv::toolbox::string_operator {
    using namespace agv::core;

    namespace
    {
        /// @brief 六种处理规则，与属性 Operation 的字符串 ID 一一对应。
        enum class OperationKind
        {
            kTrim,
            kSubstring,
            kSplitPick,
            kReplace,
            kConcat,
            kCaseConvert
        };

        /// @brief 一次执行所需的全部规则参数（未用到的字段保持默认值）。
        struct OperationParams
        {
            OperationKind kind = OperationKind::kTrim;
            int start_index = 0;
            int length = 0;
            String delimiter;
            int segment_index = 1;
            String find_text;
            String replace_text;
            String append_text;
            int case_target = kCaseUpper;
        };

        bool IsAsciiSpace(unsigned char c)
        {
            return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
        }

        /// @brief UTF-8 连续字节的高两位为 10，可作为“非首字节”判据。
        bool IsUtf8LeadByte(unsigned char c)
        {
            return (c & 0xC0) != 0x80;
        }

        size_t Utf8CharCount(const String& text)
        {
            size_t count = 0;
            for(size_t i = 0; i < text.size(); ++i){
                if(IsUtf8LeadByte(static_cast<unsigned char>(text[i]))){
                    ++count;
                }
            }
            return count;
        }

        /// @brief 按 UTF-8 码点切片：按字节截断会把多字节字符切成半个，界面显示为乱码。
        String Utf8Slice(const String& text, size_t begin, size_t length)
        {
            const size_t total = Utf8CharCount(text);
            const size_t clamped_begin = std::min(begin, total);
            const size_t clamped_length = std::min(length, total - clamped_begin);
            size_t char_index = 0;
            size_t byte_begin = text.size();
            size_t byte_end = text.size();
            for(size_t i = 0; i < text.size(); ++i){
                if(!IsUtf8LeadByte(static_cast<unsigned char>(text[i]))){
                    continue;
                }
                if(char_index == clamped_begin){
                    byte_begin = i;
                }
                if(char_index == clamped_begin + clamped_length){
                    byte_end = i;
                    break;
                }
                ++char_index;
            }
            return text.substr(byte_begin, byte_end - byte_begin);
        }

        String TrimWhitespace(const String& text)
        {
            size_t begin = 0;
            size_t end = text.size();
            while(begin < end && IsAsciiSpace(static_cast<unsigned char>(text[begin]))){
                ++begin;
            }
            while(end > begin && IsAsciiSpace(static_cast<unsigned char>(text[end - 1]))){
                --end;
            }
            return text.substr(begin, end - begin);
        }

        /// @brief 按字面量分割（不做正则）；保留空段，便于“段号”与用户预期一致。
        std::vector<String> SplitByDelimiter(const String& text, const String& delimiter)
        {
            std::vector<String> segments;
            size_t start = 0;
            while(true){
                const size_t pos = text.find(delimiter, start);
                if(pos == String::npos){
                    segments.push_back(text.substr(start));
                    break;
                }
                segments.push_back(text.substr(start, pos - start));
                start = pos + delimiter.size();
            }
            return segments;
        }

        String ReplaceAll(const String& text, const String& from, const String& to)
        {
            String replaced;
            size_t start = 0;
            while(true){
                const size_t pos = text.find(from, start);
                if(pos == String::npos){
                    replaced.append(text, start, String::npos);
                    break;
                }
                replaced.append(text, start, pos - start);
                replaced.append(to);
                start = pos + from.size();
            }
            return replaced;
        }

        String ToLowerAscii(const String& text)
        {
            String lowered = text;
            for(auto& ch : lowered){
                if(ch >= 'A' && ch <= 'Z'){
                    ch = static_cast<char>(ch + 32);
                }
            }
            return lowered;
        }

        String ToUpperAscii(const String& text)
        {
            String uppered = text;
            for(auto& ch : uppered){
                if(ch >= 'a' && ch <= 'z'){
                    ch = static_cast<char>(ch - 32);
                }
            }
            return uppered;
        }

        std::optional<OperationKind> ParseOperation(const String& id)
        {
            if(id == kOpTrim){
                return OperationKind::kTrim;
            }
            if(id == kOpSubstring){
                return OperationKind::kSubstring;
            }
            if(id == kOpSplitPick){
                return OperationKind::kSplitPick;
            }
            if(id == kOpReplace){
                return OperationKind::kReplace;
            }
            if(id == kOpConcat){
                return OperationKind::kConcat;
            }
            if(id == kOpCaseConvert){
                return OperationKind::kCaseConvert;
            }
            return std::nullopt;
        }

        /// @brief 执行一次规则；成功时 result 可以是空串（空串是合法结果，不代表失败）。
        bool ApplyOperation(const OperationParams& params, const String& input, String* result, String* error)
        {
            switch(params.kind){
                case OperationKind::kTrim:
                    *result = TrimWhitespace(input);
                    return true;
                case OperationKind::kSubstring: {
                    if(params.start_index < 0){
                        *error = "Start index must not be negative";
                        return false;
                    }
                    if(params.length < 0){
                        *error = "Length must not be negative";
                        return false;
                    }
                    const size_t total = Utf8CharCount(input);
                    if(static_cast<size_t>(params.start_index) > total){
                        *error = "Start index " + std::to_string(params.start_index) + " is beyond input length " + std::to_string(total);
                        return false;
                    }
                    *result = Utf8Slice(input, static_cast<size_t>(params.start_index), static_cast<size_t>(params.length));
                    return true;
                }
                case OperationKind::kSplitPick: {
                    if(params.delimiter.empty()){
                        *error = "Delimiter must not be empty";
                        return false;
                    }
                    if(params.segment_index < 1){
                        *error = "Segment index must be at least 1";
                        return false;
                    }
                    const std::vector<String> segments = SplitByDelimiter(input, params.delimiter);
                    if(static_cast<size_t>(params.segment_index) > segments.size()){
                        *error = "Only " + std::to_string(segments.size()) + " segment(s) found, cannot pick segment " + std::to_string(params.segment_index);
                        return false;
                    }
                    *result = segments[static_cast<size_t>(params.segment_index) - 1];
                    return true;
                }
                case OperationKind::kReplace: {
                    if(params.find_text.empty()){
                        *error = "Find text must not be empty";
                        return false;
                    }
                    *result = ReplaceAll(input, params.find_text, params.replace_text);
                    return true;
                }
                case OperationKind::kConcat:
                    *result = input + params.append_text;
                    return true;
                case OperationKind::kCaseConvert:
                    *result = params.case_target == kCaseUpper ? ToUpperAscii(input) : ToLowerAscii(input);
                    return true;
            }
            *error = "Unsupported operation";
            return false;
        }

        /// @brief 写入前校验：非法配置直接拒绝，属性保持原值，避免把错误留到运行期。
        bool ValidatePropertyValue(const PinKey& key, const PropertyValue& value, const String& tool_name)
        {
            const auto reject = [&key, &tool_name](const String& reason){
                AGV_LOG_WARN("Property:{} rejected, tool:{}: {}", key, tool_name, reason);
                return false;
            };
            if(key == kOperation){
                if(value.type != DataType::kString || !ParseOperation(value.string_value).has_value()){
                    return reject("unsupported operation id");
                }
                return true;
            }
            if(key == kStartIndex || key == kLength){
                if(value.type != DataType::kInt || value.int_value < 0){
                    return reject("value must be a non-negative integer");
                }
                return true;
            }
            if(key == kSegmentIndex){
                if(value.type != DataType::kInt || value.int_value < 1){
                    return reject("value must be an integer not less than 1");
                }
                return true;
            }
            if(key == kCaseTarget){
                if(value.type != DataType::kInt || (value.int_value != kCaseLower && value.int_value != kCaseUpper)){
                    return reject("value must be 0 (lower) or 1 (upper)");
                }
                return true;
            }
            return true;
        }
    }

    StringOperatorTool::StringOperatorTool(const std::string& iid)
        :Tool(iid)
    {
        // 输入 Pin 声明为 optional：未绑定时不参与 Pin 兼容校验，输入文本改由 UseUpstream/ManualInput 决定。
        declareSinkPins({{kInputString, DataSpec::SingleString(), "Input string", true}});
        declareSourcePins({
            {kResult, DataSpec::SingleString(), "Result"},
            {kSuccess, DataSpec::SingleBool(), "Success"},
            {kErrorMessage, DataSpec::SingleString(), "Error message"},
        });
        declareProperty(kOperation, DataSpec::SingleString(), "Operation", String(kOpTrim));
        declareProperty(kManualInput, DataSpec::SingleString(), "Manual input", String());
        declareProperty(kUseUpstream, DataSpec::SingleBool(), "Use upstream input", false);
        declareProperty(kStartIndex, DataSpec::SingleInt(), "Start index", 0);
        declareProperty(kLength, DataSpec::SingleInt(), "Length", 0);
        declareProperty(kDelimiter, DataSpec::SingleString(), "Delimiter", String());
        declareProperty(kSegmentIndex, DataSpec::SingleInt(), "Segment index", 1);
        declareProperty(kFindText, DataSpec::SingleString(), "Find text", String());
        declareProperty(kReplaceText, DataSpec::SingleString(), "Replace text", String());
        declareProperty(kAppendText, DataSpec::SingleString(), "Append text", String());
        declareProperty(kCaseTarget, DataSpec::SingleInt(), "Case target", kCaseUpper);
        // 画布布局：与 StudioTool 保持一致，便于宿主在画布上定位节点。
        declareProperty("ui.x", DataSpec::SingleInt(), "Canvas X", 0);
        declareProperty("ui.y", DataSpec::SingleInt(), "Canvas Y", 0);
        declareProperty("ui.title", DataSpec::SingleString(), "Canvas Title", String());
        setPropertyValidator([this](const PinKey& key, const PropertyValue& value){
            return ValidatePropertyValue(key, value, name());
        });
    }

    StringOperatorTool::~StringOperatorTool()
    {
    }

    std::string StringOperatorTool::getClsGuid() const
    {
        return kClsId;
    }

    bool StringOperatorTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        (void)scope;
        SourcePin* result_pin = getSourcePin(kResult);
        SourcePin* success_pin = getSourcePin(kSuccess);
        SourcePin* error_pin = getSourcePin(kErrorMessage);
        if(result_pin == nullptr || success_pin == nullptr || error_pin == nullptr){
            AGV_LOG_ERROR("String operator tool:{} lost output pins", name());
            return false;
        }
        String result;
        String error;
        const bool succeeded = evaluate(&result, &error);
        // 规则失败只体现为 Success=false + ErrorMessage，下游仍可继续执行并据此分支。
        result_pin->mutableDataBuffer().setStringValue(result.c_str());
        success_pin->mutableDataBuffer().setBoolValue(succeeded);
        error_pin->mutableDataBuffer().setStringValue(error.c_str());
        if(succeeded){
            AGV_LOG_DEBUG("String operator tool:{} produced {} byte(s)", name(), result.size());
        }else{
            AGV_LOG_WARN("String operator tool:{} failed: {}", name(), error);
        }
        return true;
    }

    bool StringOperatorTool::evaluate(agv::String* result, agv::String* error) const
    {
        String input;
        if(!resolveInput(&input, error)){
            return false;
        }
        const String operation = propertyString(kOperation).value_or(String(kOpTrim));
        const auto kind = ParseOperation(operation);
        if(!kind.has_value()){
            *error = "Unsupported operation: " + operation;
            return false;
        }
        OperationParams params;
        params.kind = kind.value();
        params.start_index = propertyInt(kStartIndex).value_or(0);
        params.length = propertyInt(kLength).value_or(0);
        params.delimiter = propertyString(kDelimiter).value_or(String());
        params.segment_index = propertyInt(kSegmentIndex).value_or(1);
        params.find_text = propertyString(kFindText).value_or(String());
        params.replace_text = propertyString(kReplaceText).value_or(String());
        params.append_text = propertyString(kAppendText).value_or(String());
        params.case_target = propertyInt(kCaseTarget).value_or(kCaseUpper);
        return ApplyOperation(params, input, result, error);
    }

    bool StringOperatorTool::resolveInput(agv::String* input, agv::String* error) const
    {
        if(!propertyBool(kUseUpstream).value_or(false)){
            *input = propertyString(kManualInput).value_or(String());
            return true;
        }
        // 上游模式必须真的绑定了源引脚：未绑定就执行是一次配置错误，要明确报出来。
        const SinkPin* input_pin = getSinkPin(kInputString);
        if(input_pin == nullptr){
            *error = "Input pin is missing";
            return false;
        }
        if(input_pin->source() == nullptr){
            *error = "Upstream input is not connected";
            return false;
        }
        const char* value = input_pin->dataBuffer().getStringValue();
        *input = value != nullptr ? String(value) : String();
        return true;
    }

    void StringOperatorTool::setOperation(const agv::String& value)
    {
        setPropertyString(kOperation, value);
    }

    agv::String StringOperatorTool::operation() const
    {
        return propertyString(kOperation).value_or(String(kOpTrim));
    }

    void StringOperatorTool::setManualInput(const agv::String& value)
    {
        setPropertyString(kManualInput, value);
    }

    agv::String StringOperatorTool::manualInput() const
    {
        return propertyString(kManualInput).value_or(String());
    }

    void StringOperatorTool::setUseUpstream(bool value)
    {
        setPropertyBool(kUseUpstream, value);
    }

    bool StringOperatorTool::useUpstream() const
    {
        return propertyBool(kUseUpstream).value_or(false);
    }

    StringOperatorToolInterface* AsStringOperatorToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<StringOperatorToolInterface*>(tool);
    }

}
