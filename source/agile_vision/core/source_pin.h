/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: source_pin.h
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
 
#ifndef __agile_vision_core_source_pin_h__
#define __agile_vision_core_source_pin_h__

#include <vector>
#include "agile_vision/core/core_typedef.h"
#include "agile_vision/core/data_buffer.h"
#include "agile_vision/core/data_spec.h"

namespace agv::core {

    /// @brief 数据源端口：持有数据缓冲，并登记引用自己的下游 SinkPin。
    class AGV_CORE_API SourcePin
    {
    public:
        DataBuffer& mutableDataBuffer(){ return data_buffer_; }
        const DataBuffer& dataBuffer()const{ return data_buffer_; }
        /// @brief 登记 SinkPin，重复登记被忽略；归属与生命周期由 SinkPin 所属 Tool 保证。
        void addSinkPin(SinkPin* sink);
        void removeSinkPin(SinkPin* sink);
        void detachAll();
        const std::vector<SinkPin*>& sinks()const{ return sinks_; }
        const DataSpec& spec()const{ return spec_; }
        const String& alias()const{ return alias_; }
        void setAlias(const String& alias){ alias_ = alias; }
        Tool* owner()const{ return owner_; }
        explicit SourcePin(const DataSpec& ds);
        ~SourcePin();

    private:
        friend class Tool;
        void setOwner(Tool* owner){ owner_ = owner; }
        DataSpec spec_;
        String alias_{"null"};
        Tool* owner_ = nullptr; // 非拥有，指向所属 Tool
        DataBuffer data_buffer_;
        std::vector<SinkPin*> sinks_; // 非拥有反向索引：所有权在 SinkPin 所属 Tool
    };

}

#endif
