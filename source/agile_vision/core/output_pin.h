/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: output_pin.h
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
 
#ifndef __agile_vision_core_output_pin_h__
#define __agile_vision_core_output_pin_h__

#include <vector>
#include "agile_vision/core/pin_desc.h"
#include "agile_vision/core/data_buffer.h"

namespace agv::core {

    /// @brief 数据输出端口：持有数据缓冲，并登记引用自己的下游输入引脚。
    class AGV_CORE_API OutputPin
    {
    public:
        DataBuffer& mutableDataBuffer(){ return data_buffer_; }
        const DataBuffer& dataBuffer()const{ return data_buffer_; }
        /// @brief 登记消费者，重复登记被忽略；消费者生命周期由所属 Tool 保证。
        void attach(InputPin* consumer);
        void detach(InputPin* consumer);
        void detachAll();
        const std::vector<InputPin*>& consumers()const{ return consumers_; }
        const PinDesc& desc()const{ return desc_; }
        PinDesc& mutableDesc(){ return desc_; }
        explicit OutputPin(const DataSpec& ds);
        ~OutputPin();

    private:
        PinDesc desc_;
        DataBuffer data_buffer_;
        std::vector<InputPin*> consumers_; // 非拥有，指向下游 InputPin
    };

}

#endif
