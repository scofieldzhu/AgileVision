/* 
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: proxy_combine.hpp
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

#ifndef __agile_vision_graphics_proxy_combine_hpp__
#define __agile_vision_graphics_proxy_combine_hpp__

#include <cstddef>
#include "agile_vision/basic/basic_typedef.h"
#include "agile_vision/basic/portable_stream.h"
#include "agile_vision/graphics/is_serializable.hpp"

namespace agv {

    // 顺序拼接任意数量（含 3 个及以上）的可序列化代理；仅保留静态组合接口，Ref 双特化已移除。
    template <class... Proxies>
    class ProxyCombine
    {
    public:
        static_assert((IsSerializable<Proxies, BytePtr, ConsBytePtr> && ...), "Only serializable proxies are allowed!");

        static void writeTo(detail::ByteWriter& writer, const Proxies&... ps)
        {
            (ps.writeTo(writer), ...);
        }

        static ByteBuffer serializeToBytes(const Proxies&... ps)
        {
            ByteBuffer out;
            detail::ByteWriter writer(out);
            writeTo(writer, ps...);
            return out;
        }

        static size_t loadBytes(ConsBytePtr byte_data, size_t size, Proxies&... ps)
        {
            if(byte_data == nullptr){
                return 0;
            }
            size_t consumed = 0;
            const auto load_one = [&](auto& p) -> bool {
                const auto used = p.loadBytes(byte_data + consumed, size - consumed);
                if(used == 0 || used > size - consumed){
                    return false;
                }
                consumed += used;
                return true;
            };
            const bool ok = (load_one(ps) && ...);
            return ok ? consumed : 0;
        }
    };

}

#endif // __agile_vision_graphics_proxy_combine_hpp__
