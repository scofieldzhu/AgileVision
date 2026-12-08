/* 
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: element_proxy.hpp
 *  Copyright (c) 2023-2023 scofieldzhu
 *  
 *  MIT License
 *  
 *  Permission is hereby granted, free of charge, to any person obtaining a copy
 *  of this software and associated documentation files (the "Software"), to deal
 *  in the Software without restriction, including without limitation the rights
 *  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *  copies of the Software, and to permit persons to whom the Software is
 *  furnished to do so, subject to the following conditions:
 *  
 *  The above copyright notice and this permission notice shall be included in all
 *  copies or substantial portions of the Software.
 *  
 *  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *  SOFTWARE.
 */

#ifndef __agile_vision_graphics_element_proxy_hpp__
#define __agile_vision_graphics_element_proxy_hpp__

#include <type_traits>
#include "agile_vision/basic/string_proxy.h"
#include "agile_vision/basic/portable_stream.h"

namespace agv {

    template <typename T>
    class ElementProxy
    {
    public:
        static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type!");
        using value_type = T;
        using reference = value_type&;
        using const_reference = const value_type&;

        void writeTo(detail::ByteWriter& writer)const
        {
            const auto start = writer.beginFrame(detail::kElementProxyMagic);
            detail::WriteScalar(writer.buffer(), element_);
            writer.endFrame(start);
        }

        ByteBuffer serializeToBytes()const
        {
            ByteBuffer out;
            detail::ByteWriter writer(out);
            writeTo(writer);
            return out;
        }

        size_t loadBytes(ConsBytePtr buffer, size_t size)
        {
            ConsBytePtr payload = nullptr;
            size_t payload_size = 0;
            if(!detail::ReadFramedBytes(buffer, size, detail::kElementProxyMagic, payload, payload_size)){
                return 0;
            }
            ConsBytePtr cur = payload;
            size_t left = payload_size;
            value_type loaded = value_type(0);
            if(!detail::ReadScalar(cur, left, loaded) || left != 0){
                return 0;
            }
            element_ = loaded;
            return detail::kPortableHeaderSize + payload_size;
        }

        reference mutableElement(){ return element_; }
        const_reference element()const{ return element_; }

        ElementProxy() = default;
        ElementProxy(value_type v)
            :element_(v)
        {}

    private:
        value_type element_ = value_type(0);
    };

}

#endif // __agile_vision_graphics_element_proxy_hpp__
