/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: make_text_tool.cpp
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#include "make_text_tool.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/execution_scope.h"
#include "agile_vision/core/process.h"
#include <algorithm>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace agv::toolbox::make_text {

    using namespace agv::core;

    namespace
    {
        struct FormatPlaceholder
        {
            size_t start = 0;
            size_t length = 0;
            String spec;
        };

        struct RowValue
        {
            DataType type = DataType::kInt;
            bool bool_value = false;
            int int_value = 0;
            float float_value = 0.0f;
            String string_value;
        };

        /// @brief 行格式符只允许 %d / %f / %s / %.1f..%.6f，非法写入直接拒绝。
        bool IsValidRowFormat(const String& spec)
        {
            if(spec == kFormatInt || spec == kFormatFloat || spec == kFormatString){
                return true;
            }
            if(spec.size() < 4 || spec.size() > 6 || spec[0] != '%' || spec[1] != '.' || spec.back() != 'f'){
                return false;
            }
            int precision = 0;
            for(size_t i = 2; i + 1 < spec.size(); ++i){
                if(spec[i] < '0' || spec[i] > '9'){
                    return false;
                }
                precision = precision * 10 + (spec[i] - '0');
            }
            return precision >= 1 && precision <= 6;
        }

        /// @brief 写入前校验：行编号范围与行格式符非法直接拒绝，属性保持原值。
        bool ValidatePropertyValue(const PinKey& key, const PropertyValue& value, const String& tool_name)
        {
            const auto reject = [&key, &tool_name](const String& reason){
                AGV_LOG_WARN("Property:{} rejected, tool:{}: {}", key, tool_name, reason);
                return false;
            };
            if(key == kRowIndexes){
                if(value.type != DataType::kInt || value.int_value < 1 || value.int_value > kMaxDataCount){
                    return reject("row index must be an integer in [1, 8]");
                }
                return true;
            }
            if(key == kRowData){
                if(value.type != DataType::kString){
                    return reject("row data link must be a string");
                }
                return true;
            }
            if(key == kRowFormats){
                if(value.type != DataType::kString || !IsValidRowFormat(value.string_value)){
                    return reject("row format must be %d, %f, %.Nf or %s");
                }
                return true;
            }
            return true;
        }

        /// @brief 收集 FormatText 中的有效占位符；%% 视为字面百分号，其余未知 % 序列按原文保留。
        void CollectPlaceholders(const String& format, std::vector<FormatPlaceholder>* placeholders)
        {
            for(size_t i = 0; i < format.size(); ++i){
                if(format[i] != '%'){
                    continue;
                }
                const size_t next = i + 1;
                if(next >= format.size()){
                    break;
                }
                if(format[next] == '%'){
                    i = next;
                    continue;
                }
                const size_t dot = format[next] == '.' ? next + 1 : next;
                size_t digits = dot;
                while(digits < format.size() && format[digits] >= '0' && format[digits] <= '9'){
                    ++digits;
                }
                const char conv = digits < format.size() ? format[digits] : '\0';
                const bool plain = dot == next && (conv == 'd' || conv == 'f' || conv == 's');
                const bool precise = dot == next + 1 && digits > dot && conv == 'f';
                if(plain || precise){
                    const size_t length = digits + 1 - i;
                    placeholders->push_back({i, length, format.substr(i, length)});
                    i = digits;
                }
            }
        }

        int PrecisionOf(const String& spec)
        {
            const size_t dot = spec.find('.');
            if(dot == String::npos || dot + 1 >= spec.size()){
                return 6;
            }
            return std::clamp(std::stoi(spec.substr(dot + 1, spec.size() - dot - 2)), 1, 6);
        }

        /// @brief 按行格式符把单个上游值转为文本；格式与上游类型不一致时做安全转换。
        String FormatScalar(const RowValue& value, const String& spec)
        {
            char buffer[64] = {0};
            if(spec == kFormatInt){
                switch(value.type){
                    case DataType::kBool: return value.bool_value ? "1" : "0";
                    case DataType::kInt: return std::to_string(value.int_value);
                    case DataType::kFloat: return std::to_string(static_cast<int>(value.float_value));
                    case DataType::kString: {
                        try{
                            size_t pos = 0;
                            const int parsed = std::stoi(value.string_value, &pos);
                            if(pos == value.string_value.size()){
                                return std::to_string(parsed);
                            }
                        }catch(...){
                            // 无法解析为整数时回退为 0，避免中断整个流程。
                        }
                        AGV_LOG_WARN("MakeText cannot parse string as int, fallback to 0");
                        return "0";
                    }
                    default: return "0";
                }
            }
            if(spec == kFormatString){
                switch(value.type){
                    case DataType::kBool: return value.bool_value ? "1" : "0";
                    case DataType::kInt: return std::to_string(value.int_value);
                    case DataType::kFloat:
                        std::snprintf(buffer, sizeof(buffer), "%g", static_cast<double>(value.float_value));
                        return String(buffer);
                    case DataType::kString: return value.string_value;
                    default: return String();
                }
            }
            const int precision = PrecisionOf(spec);
            double number = 0.0;
            switch(value.type){
                case DataType::kBool:
                    number = value.bool_value ? 1.0 : 0.0;
                    break;
                case DataType::kInt:
                    number = static_cast<double>(value.int_value);
                    break;
                case DataType::kFloat:
                    number = static_cast<double>(value.float_value);
                    break;
                case DataType::kString: {
                    try{
                        size_t pos = 0;
                        number = std::stod(value.string_value, &pos);
                        if(pos != value.string_value.size()){
                            AGV_LOG_WARN("MakeText cannot parse string as float, fallback to 0");
                            number = 0.0;
                        }
                    }catch(...){
                        AGV_LOG_WARN("MakeText cannot parse string as float, fallback to 0");
                        number = 0.0;
                    }
                    break;
                }
                default: break;
            }
            std::snprintf(buffer, sizeof(buffer), "%.*f", precision, number);
            return String(buffer);
        }

        /// @brief 将 %% 展开为单个 %，其余字符原样保留。
        String UnescapePercent(const String& text)
        {
            String result;
            result.reserve(text.size());
            for(size_t i = 0; i < text.size(); ++i){
                if(text[i] == '%' && i + 1 < text.size() && text[i + 1] == '%'){
                    result.push_back('%');
                    ++i;
                }else{
                    result.push_back(text[i]);
                }
            }
            return result;
        }
    }

    MakeTextTool::MakeTextTool(const std::string& iid)
        : Tool(iid)
    {
        // 不创建任何输入 SinkPin：数据行以属性列表存储，运行时按引用解析上游 SourcePin。
        declareSourcePins({
            {kText, DataSpec::SingleString(), "Generated text"},
        });
        declareProperty(kFormatText, DataSpec::SingleString(), "Format text", String(kDefaultFormatText));
        declareProperty(kWriteLog, DataSpec::SingleBool(), "Write log", false);
        declareProperty(kRowIndexes, DataSpec::DynamicArray(DataType::kInt), "Row indexes");
        declareProperty(kRowData, DataSpec::DynamicArray(DataType::kString), "Row data links");
        declareProperty(kRowFormats, DataSpec::DynamicArray(DataType::kString), "Row formats");
        // 画布布局：与 StudioTool 保持一致，便于宿主在画布上定位节点。
        declareProperty("ui.x", DataSpec::SingleInt(), "Canvas X", 0);
        declareProperty("ui.y", DataSpec::SingleInt(), "Canvas Y", 0);
        declareProperty("ui.title", DataSpec::SingleString(), "Canvas Title", String());
        setPropertyValidator([this](const PinKey& key, const PropertyValue& value){
            return ValidatePropertyValue(key, value, nameCopy());
        });
        initializeDefaultRows();
    }

    MakeTextTool::~MakeTextTool()
    {
    }

    std::string MakeTextTool::getClsGuid() const
    {
        return kClsId;
    }

    void MakeTextTool::initializeDefaultRows()
    {
        const String default_formats[kDefaultDataCount] = {kFormatInt, kFormatInt, kFormatFloat2};
        resizeProperty(kRowIndexes, static_cast<size_t>(kDefaultDataCount));
        resizeProperty(kRowData, static_cast<size_t>(kDefaultDataCount));
        resizeProperty(kRowFormats, static_cast<size_t>(kDefaultDataCount));
        for(int i = 0; i < kDefaultDataCount; ++i){
            setPropertyInt(kRowIndexes, i + 1, static_cast<size_t>(i));
            setPropertyString(kRowData, String(), static_cast<size_t>(i));
            setPropertyString(kRowFormats, default_formats[i], static_cast<size_t>(i));
        }
    }

    bool MakeTextTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        if(scope.isCancelled()){
            return false;
        }
        SourcePin* text_pin = getSourcePin(kText);
        if(text_pin == nullptr){
            AGV_LOG_ERROR("MakeText tool:{} lost output pin", nameCopy());
            return false;
        }
        const size_t row_count = propertySize(kRowData);
        if(row_count < static_cast<size_t>(kMinDataCount) || row_count > static_cast<size_t>(kMaxDataCount)){
            AGV_LOG_ERROR("MakeText tool:{} row count:{} is out of range", nameCopy(), static_cast<int>(row_count));
            return false;
        }
        if(propertySize(kRowIndexes) != row_count || propertySize(kRowFormats) != row_count){
            AGV_LOG_ERROR("MakeText tool:{} row property lists are inconsistent", nameCopy());
            return false;
        }
        const String format = propertyString(kFormatText).value_or(String(kDefaultFormatText));
        std::vector<FormatPlaceholder> placeholders;
        CollectPlaceholders(format, &placeholders);
        if(placeholders.size() != row_count){
            AGV_LOG_ERROR("MakeText tool:{} format placeholders:{} do not match row count:{}", nameCopy(),
                static_cast<int>(placeholders.size()), static_cast<int>(row_count));
            return false;
        }
        std::vector<String> rendered;
        rendered.reserve(row_count);
        for(size_t i = 0; i < row_count; ++i){
            const String row_spec = propertyString(kRowFormats, i).value_or(String(kFormatInt));
            String text;
            String reason;
            if(!formatRowValue(static_cast<int>(i), row_spec, &text, &reason)){
                AGV_LOG_WARN("MakeText tool:{} row:{} cannot be formatted: {}", nameCopy(), i + 1, reason);
                return false;
            }
            rendered.push_back(text);
        }
        String output;
        size_t previous = 0;
        for(size_t i = 0; i < placeholders.size(); ++i){
            const FormatPlaceholder& placeholder = placeholders[i];
            output.append(format, previous, placeholder.start - previous);
            output.append(rendered[i]);
            previous = placeholder.start + placeholder.length;
        }
        output.append(format, previous, format.size() - previous);
        output = UnescapePercent(output);
        text_pin->mutableDataBuffer().setStringValue(output.c_str());
        if(propertyBool(kWriteLog).value_or(false)){
            AGV_LOG_INFO("MakeText tool:{} generated text: {}", nameCopy(), output);
        }
        AGV_LOG_DEBUG("MakeText tool:{} produced text length:{}", nameCopy(), static_cast<int>(output.size()));
        return true;
    }

    bool MakeTextTool::formatRowValue(int index, const String& spec, String* text, String* reason) const
    {
        if(index < 0 || index >= kMaxDataCount){
            *reason = "row index out of range";
            return false;
        }
        const String reference = propertyString(kRowData, static_cast<size_t>(index)).value_or(String());
        if(reference.empty()){
            *reason = "no upstream data link";
            return false;
        }
        const size_t split = reference.rfind(kReferenceSeparator);
        if(split == String::npos || split == 0 || split + 1 >= reference.size()){
            *reason = "invalid data link format: " + reference;
            return false;
        }
        const String owner_name = reference.substr(0, split);
        const String pin_key = reference.substr(split + 1);
        const Process* process = hostProcess();
        if(process == nullptr){
            *reason = "tool is not attached to a process";
            return false;
        }
        const Tool* owner = process->findTool(owner_name, false);
        if(owner == nullptr || owner == this){
            *reason = "upstream tool not found: " + owner_name;
            return false;
        }
        const SourcePin* source = owner->getSourcePin(pin_key);
        if(source == nullptr){
            *reason = "upstream output pin not found: " + reference;
            return false;
        }
        RowValue value;
        value.type = source->spec().data_type;
        switch(value.type){
            case DataType::kBool: {
                const std::optional<bool> v = source->dataBuffer().getBoolValue(0);
                if(!v.has_value()){
                    *reason = "upstream bool value is empty";
                    return false;
                }
                value.bool_value = v.value();
                break;
            }
            case DataType::kInt: {
                const std::optional<int> v = source->dataBuffer().getIntValue(0);
                if(!v.has_value()){
                    *reason = "upstream int value is empty";
                    return false;
                }
                value.int_value = v.value();
                break;
            }
            case DataType::kFloat: {
                const std::optional<float> v = source->dataBuffer().getFloatValue(0);
                if(!v.has_value()){
                    *reason = "upstream float value is empty";
                    return false;
                }
                value.float_value = v.value();
                break;
            }
            case DataType::kString: {
                const std::optional<String> v = source->dataBuffer().getStringValueCopy(0);
                if(!v.has_value()){
                    *reason = "upstream string value is empty";
                    return false;
                }
                value.string_value = v.value();
                break;
            }
            default:
                *reason = "unsupported upstream data type";
                return false;
        }
        *text = FormatScalar(value, spec);
        return true;
    }

    void MakeTextTool::setFormatText(const agv::String& value)
    {
        setPropertyString(kFormatText, value);
    }

    agv::String MakeTextTool::formatText() const
    {
        return propertyString(kFormatText).value_or(agv::String(kDefaultFormatText));
    }

    void MakeTextTool::setDataCount(int value)
    {
        if(value < kMinDataCount || value > kMaxDataCount){
            return;
        }
        const int current = dataCount();
        if(value == current){
            return;
        }
        if(value < current){
            resizeProperty(kRowIndexes, static_cast<size_t>(value));
            resizeProperty(kRowData, static_cast<size_t>(value));
            resizeProperty(kRowFormats, static_cast<size_t>(value));
            return;
        }
        resizeProperty(kRowIndexes, static_cast<size_t>(value));
        resizeProperty(kRowData, static_cast<size_t>(value));
        resizeProperty(kRowFormats, static_cast<size_t>(value));
        for(int i = current; i < value; ++i){
            setPropertyInt(kRowIndexes, i + 1, static_cast<size_t>(i));
            setPropertyString(kRowData, String(), static_cast<size_t>(i));
            setPropertyString(kRowFormats, String(kFormatInt), static_cast<size_t>(i));
        }
    }

    int MakeTextTool::dataCount() const
    {
        return static_cast<int>(propertySize(kRowData));
    }

    void MakeTextTool::setRowData(int index, const agv::String& value)
    {
        if(index >= 0 && index < dataCount()){
            setPropertyString(kRowData, value, static_cast<size_t>(index));
        }
    }

    agv::String MakeTextTool::rowData(int index) const
    {
        if(index < 0 || index >= dataCount()){
            return String();
        }
        return propertyString(kRowData, static_cast<size_t>(index)).value_or(String());
    }

    int MakeTextTool::rowIndex(int index) const
    {
        if(index < 0 || index >= dataCount()){
            return 0;
        }
        return propertyInt(kRowIndexes, static_cast<size_t>(index)).value_or(index + 1);
    }

    void MakeTextTool::setRowFormat(int index, const agv::String& value)
    {
        if(index >= 0 && index < dataCount()){
            setPropertyString(kRowFormats, value, static_cast<size_t>(index));
        }
    }

    agv::String MakeTextTool::rowFormat(int index) const
    {
        if(index < 0 || index >= dataCount()){
            return agv::String(kFormatInt);
        }
        return propertyString(kRowFormats, static_cast<size_t>(index)).value_or(agv::String(kFormatInt));
    }

    void MakeTextTool::setWriteLog(bool value)
    {
        setPropertyBool(kWriteLog, value);
    }

    bool MakeTextTool::writeLog() const
    {
        return propertyBool(kWriteLog).value_or(false);
    }

    MakeTextToolInterface* AsMakeTextToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<MakeTextToolInterface*>(tool);
    }

}
