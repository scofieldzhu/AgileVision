/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: tool_metadata.cpp
 *   Copyright (c) 2024-2024 scofieldzhu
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

#include "tool_metadata.h"

namespace agv::core {

    bool IsToolAbiVersionSupported(int version)
    {
        // v5 起 PinMetaC 移除 deprecated 字段；旧版结构体布局不再兼容，只接受当前版本。
        return version == kToolAbiCurrent;
    }

    bool CopyToolMetadata(const ToolMetaC* c_meta, ToolMetadata* out)
    {
        if(c_meta == nullptr || out == nullptr){
            return false;
        }
        if(!IsToolAbiVersionSupported(c_meta->abi_version)){
            return false;
        }
        // clsid 是工具身份，缺失即拒绝；pin_count 必须有上限，防止畸形插件导致超大分配。
        if(c_meta->clsid == nullptr || c_meta->pin_count > kToolMetaMaxPins){
            return false;
        }
        if(c_meta->pin_count > 0 && c_meta->pins == nullptr){
            return false;
        }
        ToolMetadata result;
        result.abi_version = c_meta->abi_version;
        result.clsid = c_meta->clsid;
        result.name = c_meta->name != nullptr ? c_meta->name : "";
        result.pins.reserve(c_meta->pin_count);
        for(uint32_t i = 0; i < c_meta->pin_count; ++i){
            const auto& c_pin = c_meta->pins[i];
            if(c_pin.key == nullptr){
                return false;
            }
            // 元数据只描述输入/输出：0/1 之外的值（例如旧版 kProp=2）一律拒绝。
            if(c_pin.pin_type != static_cast<int32_t>(PinDirection::kIn) && c_pin.pin_type != static_cast<int32_t>(PinDirection::kOut)){
                return false;
            }
            if(c_pin.data_type == static_cast<int32_t>(DataType::kUnk)){
                return false;
            }
            PinMetadata pin;
            pin.key = c_pin.key;
            pin.direction = static_cast<PinDirection>(c_pin.pin_type);
            pin.data_type = static_cast<DataType>(c_pin.data_type);
            pin.array_size = c_pin.array_size;
            pin.alias = c_pin.alias != nullptr ? c_pin.alias : "";
            pin.optional = c_pin.optional != 0;
            result.pins.push_back(std::move(pin));
        }
        // v3 追加字段：v2 及更早插件的结构体不含这两个字段，读取前必须按版本做保护。
        if(c_meta->abi_version >= kToolAbiV3){
            if(c_meta->property_count > kToolMetaMaxProperties){
                return false;
            }
            if(c_meta->property_count > 0 && c_meta->properties == nullptr){
                return false;
            }
            result.properties.reserve(c_meta->property_count);
            for(uint32_t i = 0; i < c_meta->property_count; ++i){
                const auto& c_prop = c_meta->properties[i];
                if(c_prop.key == nullptr){
                    return false;
                }
                if(c_prop.data_type == static_cast<int32_t>(DataType::kUnk)){
                    return false;
                }
                if(c_prop.editor_hint < static_cast<int32_t>(PropertyEditorHint::kDefault)
                    || c_prop.editor_hint > static_cast<int32_t>(PropertyEditorHint::kExtensionMultiSelect)){
                    return false;
                }
                PropertyMetadata prop;
                prop.key = c_prop.key;
                prop.data_type = static_cast<DataType>(c_prop.data_type);
                prop.array_size = c_prop.array_size;
                prop.alias = c_prop.alias != nullptr ? c_prop.alias : "";
                prop.editor_hint = static_cast<PropertyEditorHint>(c_prop.editor_hint);
                result.properties.push_back(std::move(prop));
            }
        }
        // v4 追加的默认值数组：只有声明了 v4 才读取该字段，低版本结构体里没有它。
        if(c_meta->abi_version >= kToolAbiV4 && c_meta->property_defaults != nullptr){
            for(size_t i = 0; i < result.properties.size(); ++i){
                const char* default_text = c_meta->property_defaults[i];
                if(default_text != nullptr){
                    result.properties[i].default_text = default_text;
                }
            }
        }
        *out = std::move(result);
        return true;
    }

}
