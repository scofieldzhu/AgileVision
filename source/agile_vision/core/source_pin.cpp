/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: source_pin.cpp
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
 
#include "source_pin.h"
#include "sink_pin.h"
#include <algorithm>

namespace agv::core {

    SourcePin::SourcePin(const DataSpec& ds)
        : spec_(ds),
        data_buffer_(ds)
    {
    }

    SourcePin::~SourcePin()
    {
        // 上游先销毁时，清掉下游 SinkPin 里的悬垂引用。
        // 先搬走列表：unbind() 内部会回调 removeSinkPin(this)，直接遍历会被修改。
        auto sinks = std::move(sinks_);
        sinks_.clear();
        for(auto* sink : sinks){
            if(sink != nullptr){
                sink->unbind();
            }
        }
    }

    void SourcePin::addSinkPin(SinkPin* sink)
    {
        if(sink == nullptr){
            return;
        }
        if(std::find(sinks_.begin(), sinks_.end(), sink) == sinks_.end()){
            sinks_.push_back(sink);
        }
    }

    void SourcePin::removeSinkPin(SinkPin* sink)
    {
        if(sink == nullptr){
            return;
        }
        auto it = std::remove(sinks_.begin(), sinks_.end(), sink);
        sinks_.erase(it, sinks_.end());
    }

    void SourcePin::detachAll()
    {
        sinks_.clear();
    }

}
