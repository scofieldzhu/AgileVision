/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: tool_property.h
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

#include "tool_property.h"

namespace agv::core {

    PropertyValue PropertyValue::Int(int v)
    {
        PropertyValue value;
        value.type = DataType::kInt;
        value.int_value = v;
        return value;
    }

    PropertyValue PropertyValue::Float(float v)
    {
        PropertyValue value;
        value.type = DataType::kFloat;
        value.float_value = v;
        return value;
    }

    PropertyValue PropertyValue::Bool(bool v)
    {
        PropertyValue value;
        value.type = DataType::kBool;
        value.bool_value = v;
        return value;
    }

    PropertyValue PropertyValue::Str(const String &s)
    {
        PropertyValue value;
        value.type = DataType::kString;
        value.string_value = s;
        return value;
    }

    PropertyValue PropertyValue::Bytes(const ByteBuffer &b)
    {
        PropertyValue value;
        value.type = DataType::kBytes;
        value.bytes_value = b;
        return value;
    }

    String PropertyValue::toText() const
    {
        if(type == DataType::kInt){
            return std::to_string(int_value);
        }
        if(type == DataType::kFloat){
            return std::to_string(float_value);
        }
        if(type == DataType::kString){
            return string_value;
        }
        if(type == DataType::kBool){
            return bool_value ? "true" : "false";
        }
        if(type == DataType::kBytes){
            return "<" + std::to_string(bytes_value.size()) + " bytes>";
        }
        return String();
    }

    ToolProperty::ToolProperty(const DataSpec &ds)
        : desc_{ds},
        data_buffer_(ds)
    {
    }

    ToolProperty::~ToolProperty()
    {
    }

    ByteBuffer ToolProperty::serializeToBytes() const
    {
        return data_buffer_.serializeToBytes();
    }

    size_t ToolProperty::loadBytes(ConsBytePtr buffer, size_t size)
    {
        return data_buffer_.loadBytes(buffer, size);
    }

}
