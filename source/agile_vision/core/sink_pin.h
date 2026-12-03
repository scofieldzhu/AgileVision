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
 
#ifndef __agile_vision_core_input_pin_h__
#define __agile_vision_core_input_pin_h__

#include "agile_vision/core/data_buffer.h"
#include "agile_vision/core/pin_desc.h"
#include "agile_vision/core/source_ref.h"
#include "agile_vision/core/property.h"

namespace agv::core {

    /// @brief 数据输入端口：引用上游 SourcePin；可选携带 fallback 默认值，未绑定时可读。
    class AGV_CORE_API SinkPin
    {
    public:
        void bind(const SourceRef& pi);
        void unbind();
        const SourceRef& sourceRef()const{ return source_ref_; }
        bool optional()const{ return optional_; }
        void setOptional(bool s){ optional_ = s; }
        /// @brief 安装 fallback 默认值（仅定长标量）；已绑定时不生效。
        void setDefaultValue(const PropertyValue& v);
        bool hasFallback()const{ return has_fallback_; }
        /// @brief 有值可读：已绑定或安装了 fallback。
        bool hasValue()const{ return static_cast<bool>(source_ref_) || has_fallback_; }
        /// @brief 生效数据缓冲：已绑定读上游，未绑定读 fallback。
        const DataBuffer& dataBuffer()const;
        const PinDesc& desc()const{ return desc_; }
        PinDesc& mutableDesc(){ return desc_; }
        explicit SinkPin(const DataSpec& ds, bool optional = false);
        ~SinkPin();

    private:
        PinDesc desc_;
        bool optional_ = false;
        bool has_fallback_ = false;
        SourceRef source_ref_;
        DataBuffer fallback_;
    };

}

#endif
