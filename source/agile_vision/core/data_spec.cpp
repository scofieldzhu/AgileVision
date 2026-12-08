/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: data_spec.cpp  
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

#include "data_spec.h"
#include "agile_vision/graphics/array_x.hpp"

namespace agv::core {

    namespace{
        using Arry3u = agv::ArrayX<unsigned int, 3>;
    }

    ByteBuffer DataSpec::serializeToBytes() const
    {
        Arry3u arry_d = {(unsigned int)major_type, subtype, arry_size};
        return arry_d.serializeToBytes();
    }

    size_t DataSpec::loadBytes(ConsBytePtr buffer, size_t size)
    {
        Arry3u arry_d;
        const auto finish_bytes = arry_d.loadBytes(buffer, size);
        if(finish_bytes == 0){
            return 0;
        }
        major_type = static_cast<DataType>(arry_d[0]);
        subtype = arry_d[1];
        arry_size = arry_d[2];
        return finish_bytes;
    }

    bool DataSpec::compatibleWith(const DataSpec &ds) const
    {
        // 非法/未赋值的类型不参与兼容判定，避免两个「无类型」规格互相连通。
        if(!IsValidDataType(major_type) || !IsValidDataType(ds.major_type)){
            return false;
        }
        return ds.major_type == major_type && ds.subtype == subtype && ds.arry_size == arry_size;
    }

}

