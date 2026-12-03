/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: input_pin.cpp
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
 
#include "sink_pin.h"
#include "source_pin.h"
#include "agile_vision/basic/log_service.h"

namespace agv::core {

    SinkPin::SinkPin(const DataSpec &ds, bool optional)
        : desc_(ds),
        optional_(optional),
        fallback_(ds)
    {
    }

    SinkPin::~SinkPin()
    {
    }

    void SinkPin::bind(const SourceRef& pi)
    {
        source_ref_ = pi;
    }

    void SinkPin::unbind()
    {
        source_ref_.pin = nullptr;
    }

    void SinkPin::setDefaultValue(const PropertyValue& v)
    {
        if(v.isNull()){
            return;
        }
        if(v.type == DataType::kInt && desc_.spec.major_type == DataType::kInt){
            fallback_.setIntValue(v.int_value);
        }else if(v.type == DataType::kFloat && desc_.spec.major_type == DataType::kFloat){
            fallback_.setFloatValue(v.float_value);
        }else if(v.type == DataType::kString && desc_.spec.major_type == DataType::kString){
            fallback_.setStringValue(v.string_value.c_str());
        }else if(v.type == DataType::kBytes && desc_.spec.major_type == DataType::kBytes && !v.bytes_value.empty()){
            fallback_.setBytesValue(v.bytes_value.data(), v.bytes_value.size());
        }else{
            AGV_LOG_WARN("Input pin fallback type mismatches its spec");
            return;
        }
        has_fallback_ = true;
    }

    const DataBuffer& SinkPin::dataBuffer() const
    {
        if(source_ref_){
            return source_ref_.pin->dataBuffer();
        }
        return fallback_;
    }

}
