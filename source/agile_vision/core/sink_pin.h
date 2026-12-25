/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: sink_pin.h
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
 
#ifndef __agile_vision_core_sink_pin_h__
#define __agile_vision_core_sink_pin_h__

#include "agile_vision/core/core_typedef.h"
#include "agile_vision/core/data_buffer.h"
#include "agile_vision/core/data_spec.h"
#include "agile_vision/core/tool_property.h"

namespace agv::core {

    /// @brief 数据输入端口：引用上游 SourcePin；可选携带 fallback 默认值，未绑定时可读。
    class AGV_CORE_API SinkPin
    {
    public:
        /// @brief 绑定上游源引脚与其在源工具中的 key；传 nullptr 表示解除绑定。
        void bind(SourcePin* source, const PinKey& source_key);
        void unbind();
        SourcePin* source()const{ return source_; }
        const PinKey& sourceKey()const{ return source_key_; }
        bool optional()const{ return optional_; }
        void setOptional(bool s){ optional_ = s; }
        /// @brief 安装 fallback 默认值（仅定长标量）；已绑定时不生效。
        void setDefaultValue(const PropertyValue& v);
        bool hasFallback()const{ return has_fallback_; }
        /// @brief 有值可读：已绑定或安装了 fallback。
        bool hasValue()const{ return source_ != nullptr || has_fallback_; }
        /// @brief 生效数据缓冲：已绑定读上游，未绑定读 fallback。
        const DataBuffer& dataBuffer()const;
        const DataSpec& spec()const{ return spec_; }
        const String& alias()const{ return alias_; }
        void setAlias(const String& alias){ alias_ = alias; }
        explicit SinkPin(const DataSpec& ds, bool optional = false);
        ~SinkPin();

    private:
        DataSpec spec_;
        String alias_{"null"};
        bool optional_ = false;
        bool has_fallback_ = false;
        SourcePin* source_ = nullptr; // 非拥有：源引脚归属其所在 Tool
        PinKey source_key_;           // 源引脚在源工具中的 key，供连接表/持久化使用
        DataBuffer fallback_;
    };

}

#endif
