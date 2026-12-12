/* 
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: text.h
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

#ifndef __agile_vision_graphics_text_h__
#define __agile_vision_graphics_text_h__

#include <cstddef>
#include <string>
#include <utility>
#include "agile_vision/basic/basic_typedef.h"
#include "agile_vision/basic/portable_stream.h"
#include "agile_vision/graphics/graphics_typedef.h"
#include "agile_vision/graphics/color.h"

namespace agv {

    // 文本图元：内容 + 位置 + 颜色 + 字号。
    struct Text
    {
        String content;
        Point2D<float> position{};
        Color color{};
        float font_size = 12.0f;

        void writeTo(detail::ByteWriter& writer)const
        {
            const auto start = writer.beginFrame(detail::kTextMagic);
            // 直接写字符串帧，避免为 content 构造一次性包装对象。
            detail::WriteString(writer.buffer(), content);
            position.writeTo(writer);
            color.writeTo(writer);
            detail::WriteScalar(writer.buffer(), font_size);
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
            if(!detail::ReadFramedBytes(buffer, size, detail::kTextMagic, payload, payload_size)){
                return 0;
            }
            ConsBytePtr cur = payload;
            size_t left = payload_size;

            std::string content_text;
            auto used = detail::ReadString(cur, left, content_text);
            if(used == 0 || used > left){
                return 0;
            }
            cur += used;
            left -= used;

            Point2D<float> pos;
            used = pos.loadBytes(cur, left);
            if(used == 0 || used > left){
                return 0;
            }
            cur += used;
            left -= used;

            Color col;
            used = col.loadBytes(cur, left);
            if(used == 0 || used > left){
                return 0;
            }
            cur += used;
            left -= used;

            float fs = 0.0f;
            if(!detail::ReadScalar(cur, left, fs) || left != 0){
                return 0;
            }

            content = std::move(content_text);
            position = pos;
            color = col;
            font_size = fs;
            return detail::kPortableHeaderSize + payload_size;
        }
    };

}

#endif // __agile_vision_graphics_text_h__
