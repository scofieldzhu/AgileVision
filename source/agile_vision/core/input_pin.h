/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: input_pin.h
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

#include "agile_vision/core/pin_desc.h"
#include "agile_vision/core/produce_info.h"

namespace agv::core {

    /// @brief 数据输入端口：只负责引用上游 OutputPin，本身不存储数据缓冲。
    class AGV_CORE_API InputPin
    {
    public:
        void bind(const ProduceInfo& pi);
        void unbind();
        const ProduceInfo& produceInfo()const{ return produce_info_; }
        bool optional()const{ return optional_; }
        void setOptional(bool s){ optional_ = s; }
        const PinDesc& desc()const{ return desc_; }
        PinDesc& mutableDesc(){ return desc_; }
        explicit InputPin(const DataSpec& ds, bool optional = false);
        ~InputPin();

    private:
        PinDesc desc_;
        bool optional_ = false;
        ProduceInfo produce_info_;
    };

}

#endif
