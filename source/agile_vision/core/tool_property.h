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
#ifndef __agile_vision_core_tool_property_h__
#define __agile_vision_core_tool_property_h__

#include "agile_vision/core/core_typedef.h"
#include "agile_vision/core/data_buffer.h"

namespace agv::core {

    /// @brief 属性的值视图：用于默认值、写入前校验与变更通知。
    /// 一次只承载一个标量值；数组属性逐元素传递，复杂状态用 bytes 承载。
    struct PropertyValue
    {
        DataType type = DataType::kUnk;
        int int_value = 0;
        float float_value = 0.0f;
        bool bool_value = false;
        String string_value;
        ByteBuffer bytes_value;
        static PropertyValue Int(int v);
        static PropertyValue Float(float v);
        static PropertyValue Bool(bool v);
        static PropertyValue Str(const String& s);
        static PropertyValue Bytes(const ByteBuffer& b);
        bool isNull()const{ return type == DataType::kUnk; }
        /// @brief 供 UI/日志展示的单行文本；bytes 只显示长度。
        String toText()const;
    };

    /// @brief 属性的描述值：数据规格、显示别名与声明时的默认值。
    /// 属性的语义（含义、约束、联动）由声明它的 Tool 子类负责。
    struct PropertyDesc
    {
        DataSpec spec;
        String alias;
        PropertyValue default_value;
        PropertyEditorHint editor_hint = PropertyEditorHint::kDefault;
    };

    /// @brief 一个属性的存储值：描述 + 按 DataSpec 存放的 DataBuffer。
    /// 属性不是引脚，不参与数据流连接，也不出现在引脚表中。
    class AGV_CORE_API ToolProperty
    {
    public:
        ByteBuffer serializeToBytes()const;
        size_t loadBytes(ConsBytePtr buffer, size_t size);
        const PropertyDesc& desc()const{ return desc_; }
        PropertyDesc& mutableDesc(){ return desc_; }
        DataBuffer& mutableDataBuffer(){ return data_buffer_; }
        const DataBuffer& dataBuffer()const{ return data_buffer_; }
        explicit ToolProperty(const DataSpec& ds);
        ~ToolProperty();

    private:
        PropertyDesc desc_;
        DataBuffer data_buffer_;
    };

}

#endif
