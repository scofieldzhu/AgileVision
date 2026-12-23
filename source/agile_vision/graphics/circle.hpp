/* 
 *  AgileVision is a generic vision framework, which provides functional modules
 *  to make it easier to build vision solutions.
 *  
 *  File: circle.hpp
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

#ifndef __agile_vision_graphics_circle_hpp__
#define __agile_vision_graphics_circle_hpp__

#include <cmath>
#include <numbers>
#include <type_traits>
#include "agile_vision/graphics/point2.hpp"
#include "agile_vision/graphics/element_proxy.hpp"
#include "agile_vision/graphics/proxy_combine.hpp"

namespace agv {

    template <typename T>
    class Circle final
    {
    public:
        static_assert(std::is_same_v<T, int> || std::is_same_v<T, float>, "T must be int or float!");
        using value_type = T;
        using point_type = Point2D<value_type>;
        using float_proxy = ElementProxy<float>;

        void writeTo(detail::ByteWriter& writer)const
        {
            float_proxy fp(radius_);
            ProxyCombine<point_type, float_proxy>::writeTo(writer, center_, fp);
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
            if(buffer == nullptr){
                return 0;
            }
            point_type center;
            float_proxy fp(0.0f);
            auto consumed = ProxyCombine<point_type, float_proxy>::loadBytes(buffer, size, center, fp);
            if(consumed == 0){
                return 0;
            }
            center_ = center;
            radius_ = fp.element();
            return consumed;
        }

        void setCenter(value_type x, value_type y){ center_ = point_type{x, y}; }
        void setCenter(const point_type& pt){ center_ = pt; }
        const point_type& center()const{ return center_; }
        void setRadius(float r){ radius_ = r; }
        float radius()const{ return radius_; }

        double area()const{ return std::numbers::pi * radius_ * radius_; }
        double circumference()const{ return 2.0 * std::numbers::pi * radius_; }
        bool contains(const point_type& pt)const{ return center_.distance(pt) <= radius_; }

        Circle(const point_type& pt, float r)
            :center_(pt),
            radius_(r)
        {}

        Circle() = default;

    private:
        point_type center_{};
        float radius_ = 0.0f;
    };

}

#endif // __agile_vision_graphics_circle_hpp__
