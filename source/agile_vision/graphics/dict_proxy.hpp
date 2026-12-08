/* 
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: dict_proxy.hpp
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

#ifndef __agile_vision_graphics_dict_proxy_hpp__
#define __agile_vision_graphics_dict_proxy_hpp__

#include <map>
#include "agile_vision/basic/string_proxy.h"
#include "agile_vision/basic/portable_stream.h"
#include "agile_vision/graphics/vec_proxy.hpp"

namespace agv {

    template <typename T>
    concept ArithStringType = std::is_arithmetic_v<T> || std::same_as<T, std::string>;

    template <class K, class V>
    class DictProxy
    {
    public:
        static_assert(ArithStringType<K>);
        static_assert(VecProxyMember<V>, "V must be a VecProxy member type");
        using key_type = K;
        using key_vec_proxy_type = VecProxy<key_type>;
        using value_type = V;
        using value_vec_proxy_type = VecProxy<value_type>;
        using map_type = std::map<K, V>;
        using map_reference = std::map<K, V>&;
        using const_map_reference = const std::map<K, V>&;

        static void writeTo(detail::ByteWriter& writer, const_map_reference map)
        {
            const auto start = writer.beginFrame(detail::kDictProxyMagic);
            key_vec_proxy_type keys;
            value_vec_proxy_type values;
            for(const auto& kv : map){
                keys.mutableData().push_back(kv.first);
                values.mutableData().push_back(kv.second);
            }
            keys.writeTo(writer);
            values.writeTo(writer);
            writer.endFrame(start);
        }

        static ByteBuffer serializeToBytes(const_map_reference map)
        {
            ByteBuffer out;
            detail::ByteWriter writer(out);
            writeTo(writer, map);
            return out;
        }

        ByteBuffer serializeToBytes()const
        {
            return serializeToBytes(map_);
        }

        static size_t loadBytes(map_reference map, ConsBytePtr byte_data, size_t size)
        {
            ConsBytePtr payload = nullptr;
            size_t payload_size = 0;
            if(!detail::ReadFramedBytes(byte_data, size, detail::kDictProxyMagic, payload, payload_size)){
                return 0;
            }
            ConsBytePtr cur = payload;
            size_t left = payload_size;

            key_vec_proxy_type keys;
            auto finish_bytes = keys.loadBytes(cur, left);
            if(finish_bytes == 0 || finish_bytes > left){
                return 0;
            }
            left -= finish_bytes;
            cur += finish_bytes;

            value_vec_proxy_type values;
            finish_bytes = values.loadBytes(cur, left);
            if(finish_bytes == 0 || finish_bytes > left){
                return 0;
            }
            left -= finish_bytes;
            cur += finish_bytes;

            if(left != 0){
                return 0;
            }
            // 键与值数量必须一致，否则判为畸形帧。
            if(keys.data().size() != values.data().size()){
                return 0;
            }
            map.clear();
            const auto count = keys.data().size();
            auto hint = map.end();
            for(size_t i = 0; i < count; ++i){
                hint = map.emplace_hint(hint, keys.data()[i], values.data()[i]);
            }
            return detail::kPortableHeaderSize + payload_size;
        }

        size_t loadBytes(ConsBytePtr byte_data, size_t size)
        {
            return loadBytes(map_, byte_data, size);
        }

        map_reference mutableData(){ return map_; }
        const_map_reference data()const{ return map_; }

        DictProxy() = default;

    private:
        map_type map_;
    };

}

#endif // __agile_vision_graphics_dict_proxy_hpp__
