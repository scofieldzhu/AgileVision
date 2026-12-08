 /*
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: vec_proxy.hpp  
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
#ifndef __agile_vision_graphics_vec_proxy_hpp__
#define __agile_vision_graphics_vec_proxy_hpp__

#include <iterator>
#include <algorithm>
#include <type_traits>
#include "agile_vision/basic/string_proxy.h"
#include "agile_vision/basic/portable_stream.h"
#include "agile_vision/graphics/is_serializable.hpp"
#include "agile_vision/graphics/default_creator.hpp"

namespace agv {

    template <class E>
    concept VecProxySerializableMember = VecMemberSerializable<E, BytePtr, ConsBytePtr> && !std::same_as<E, StringProxy>;

    // std::byte 与算术类型一样按单字节标量编码。
    template <class E>
    concept VecProxyScalar = std::is_arithmetic_v<E> || std::same_as<E, Byte>;

    template <class E>
    concept VecProxyMember = VecProxySerializableMember<E> || VecProxyScalar<E> || std::same_as<E, std::string>;

    template <class E, bool Ref = false>
    class VecProxy;

    template <class E>
    class VecProxy<E, false>
    {
    public:
        using element_type = E;
        using element_reference = E&;
        static constexpr bool kRef = false;
        static_assert(VecProxyMember<element_type>, "E is not allowed element type for VecProxy!");
        using list_type = std::vector<E>;
        using list_reference = std::vector<E>&;
        using list_const_reference = const std::vector<E>&;
        using default_creator = DefaultCreator<E>;

        static void writeTo(detail::ByteWriter& writer, list_const_reference list)
        {
            const auto start = writer.beginFrame(detail::kVecProxyMagic);
            auto& out = writer.buffer();
            detail::WriteU32(out, static_cast<uint32_t>(list.size()));
            if constexpr(VecProxyScalar<element_type>){
                for(const auto& element : list){
                    detail::WriteScalar(out, element);
                }
            }else{
                for(const auto& v : list){
                    if constexpr(std::is_same_v<element_type, std::string>){
                        detail::AppendBytes(out, StringProxy(v).serializeToBytes());
                    }else{
                        detail::AppendBytes(out, v.serializeToBytes());
                    }
                }
            }
            writer.endFrame(start);
        }

        static ByteBuffer serializeToBytes(list_const_reference list)
        {
            ByteBuffer out;
            detail::ByteWriter writer(out);
            writeTo(writer, list);
            return out;
        }

        void writeTo(detail::ByteWriter& writer)const
        {
            writeTo(writer, list_);
        }

        ByteBuffer serializeToBytes()const
        {
            return serializeToBytes(list_);
        }

        static size_t loadBytes(list_reference list, ConsBytePtr byte_data, size_t size)
        {
            ConsBytePtr payload = nullptr;
            size_t payload_size = 0;
            if(!detail::ReadFramedBytes(byte_data, size, detail::kVecProxyMagic, payload, payload_size)){
                return 0;
            }
            ConsBytePtr cur = payload;
            size_t left = payload_size;
            uint32_t element_count = 0;
            if(!detail::ReadU32(cur, left, element_count)){
                return 0;
            }
            list.clear();
            if constexpr(VecProxyScalar<element_type>){
                if(element_count > left / sizeof(element_type)){
                    return 0;
                }
                list.resize(element_count);
                for(size_t i = 0; i < element_count; ++i){
                    if(!detail::ReadScalar(cur, left, list[i])){
                        return 0;
                    }
                }
            }else{
                for(uint32_t i = 0; i < element_count; ++i){
                    E e = default_creator::Create();
                    size_t finish_size = 0;
                    if constexpr(std::is_same_v<element_type, std::string>){
                        StringProxy strp;
                        finish_size = strp.loadBytes(cur, left);
                        e = strp.stdStr();
                    }else{
                        finish_size = e.loadBytes(cur, left);
                    }
                    if(finish_size == 0 || finish_size > left){
                        return 0;
                    }
                    cur += finish_size;
                    left -= finish_size;
                    list.push_back(std::move(e));
                }
            }
            if(left != 0){
                return 0;
            }
            return detail::kPortableHeaderSize + payload_size;
        }

        size_t loadBytes(ConsBytePtr byte_data, size_t size)
        {
            return loadBytes(list_, byte_data, size);
        }

        list_reference mutableData()
        {
            return list_;
        }

        list_const_reference data()const
        {
            return list_;
        }
    
        VecProxy()
        {}

    private:
        list_type list_;
    };

    template <class E>
    class VecProxy<E, true>
    {
    public:
        static constexpr bool kRef = true;
        using false_type = VecProxy<E, false>;
        using list_reference = std::vector<E>&;
        using list_const_reference = const std::vector<E>&;

        void writeTo(detail::ByteWriter& writer)const
        {
            false_type::writeTo(writer, list_);
        }

        ByteBuffer serializeToBytes()const
        {
            return false_type::serializeToBytes(list_);
        }

        size_t loadBytes(ConsBytePtr byte_data, size_t size)
        {
            return false_type::loadBytes(list_, byte_data, size);
        }

        list_reference mutableData()
        {
            return list_;
        }

        list_const_reference data()const
        {
            return list_;
        }
    
        VecProxy(list_reference list)
            :list_(list)
        {}

        ~VecProxy()
        {}

    private:
        list_reference list_;
    };

}

#endif // __agile_vision_graphics_vec_proxy_hpp__