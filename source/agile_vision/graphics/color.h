/* 
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: color.h
 *  Copyright (c) 2024-2024 scofieldzhu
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

#ifndef __agile_vision_graphics_color_h__
#define __agile_vision_graphics_color_h__

#include <cstdint>
#include "agile_vision/basic/basic_typedef.h"
#include "agile_vision/basic/portable_stream.h"

namespace agv {

    // RGBA 颜色（各通道 0~255），用于图元填充/描边。
    struct Color
    {
        std::uint8_t r{};
        std::uint8_t g{};
        std::uint8_t b{};
        std::uint8_t a{255};
        bool operator==(const Color&)const = default;

        void writeTo(detail::ByteWriter& writer)const
        {
            const auto start = writer.beginFrame(detail::kColorMagic);
            auto& out = writer.buffer();
            detail::WriteScalar(out, r);
            detail::WriteScalar(out, g);
            detail::WriteScalar(out, b);
            detail::WriteScalar(out, a);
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
            if(!detail::ReadFramedBytes(buffer, size, detail::kColorMagic, payload, payload_size)){
                return 0;
            }
            ConsBytePtr cur = payload;
            size_t left = payload_size;
            std::uint8_t lr{};
            std::uint8_t lg{};
            std::uint8_t lb{};
            std::uint8_t la{};
            const bool ok_r = detail::ReadScalar(cur, left, lr);
            const bool ok_g = ok_r && detail::ReadScalar(cur, left, lg);
            const bool ok_b = ok_g && detail::ReadScalar(cur, left, lb);
            const bool ok_a = ok_b && detail::ReadScalar(cur, left, la);
            if(!ok_a || left != 0){
                return 0;
            }
            r = lr;
            g = lg;
            b = lb;
            a = la;
            return detail::kPortableHeaderSize + payload_size;
        }
    };

    inline constexpr Color kWhite{255, 255, 255, 255};
    inline constexpr Color kBlack{0, 0, 0, 255};
    inline constexpr Color kRed{255, 0, 0, 255};
    inline constexpr Color kGreen{0, 255, 0, 255};
    inline constexpr Color kBlue{0, 0, 255, 255};
    inline constexpr Color kTransparent{0, 0, 0, 0};

}

#endif // __agile_vision_graphics_color_h__
