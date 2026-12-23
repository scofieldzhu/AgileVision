/* 
 *  AgileVision is a generic vision framework, which provides functional modules
 *  to make it easier to build vision solutions.
 *  
 *  File: rect.hpp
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

#ifndef __agile_vision_graphics_rect_hpp__
#define __agile_vision_graphics_rect_hpp__

#include <cmath>
#include <numbers>
#include <type_traits>
#include "agile_vision/graphics/point2.hpp"
#include "agile_vision/basic/portable_stream.h"

namespace agv {

    template <typename T>
    class Rect
    {
    public:
        static_assert(std::is_same_v<T, int> || std::is_same_v<T, float>, "T must be int or float!");
        using value_type = T;
        using point_type = Point2D<value_type>;
        using size_type = Point2D<value_type>;

        void writeTo(detail::ByteWriter& writer)const
        {
            const auto start = writer.beginFrame(detail::kRectMagic);
            lt_.writeTo(writer);
            size_.writeTo(writer);
            detail::WriteScalar(writer.buffer(), angle_);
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
            if(!detail::ReadFramedBytes(buffer, size, detail::kRectMagic, payload, payload_size)){
                return 0;
            }
            ConsBytePtr cur = payload;
            size_t left = payload_size;
            point_type lt;
            size_type sz;
            auto used = lt.loadBytes(cur, left);
            if(used == 0 || used > left){
                return 0;
            }
            cur += used;
            left -= used;
            used = sz.loadBytes(cur, left);
            if(used == 0 || used > left){
                return 0;
            }
            cur += used;
            left -= used;
            float angle = 0.0f;
            if(!detail::ReadScalar(cur, left, angle) || left != 0){
                return 0;
            }
            lt_ = lt;
            size_ = sz;
            angle_ = angle;
            return detail::kPortableHeaderSize + payload_size;
        }

        void setLeftTop(const point_type& pt){ lt_ = pt; }
        const point_type& lt()const{ return lt_; }
        void setSize(const size_type& s){ size_ = s; }
        const size_type& size()const{ return size_; }
        void setAngle(float a){ angle_ = a; }
        float angle()const{ return angle_; }

        // 宽高与面积（size 的 x/y）。
        value_type width()const{ return size_.x; }
        value_type height()const{ return size_.y; }
        double area()const{ return static_cast<double>(size_.x) * size_.y; }

        // 点是否落在矩形内：绕左上角反向旋转后做轴对齐判断（angle 按角度制）。
        bool contains(const point_type& pt)const
        {
            const double rad = angle_ * std::numbers::pi / 180.0;
            const double dx = static_cast<double>(pt.x) - lt_.x;
            const double dy = static_cast<double>(pt.y) - lt_.y;
            const double c = std::cos(rad);
            const double s = std::sin(rad);
            const double lx = dx * c + dy * s;
            const double ly = -dx * s + dy * c;
            return lx >= 0.0 && lx <= static_cast<double>(size_.x) && ly >= 0.0 && ly <= static_cast<double>(size_.y);
        }

        Rect(const point_type& pt, const size_type& size, float a)
            :lt_(pt),
            size_(size),
            angle_(a)
        {}

        Rect(value_type x, value_type y, value_type w, value_type h, float a)
            :lt_({x, y}),
            size_({w, h}),
            angle_(a)
        {}

        Rect() = default;

    private:
        point_type lt_{};
        size_type size_{};
        float angle_ = 0.0f;
    };

}

#endif // __agile_vision_graphics_rect_hpp__
