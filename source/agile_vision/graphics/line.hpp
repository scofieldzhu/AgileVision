/* 
 *  AgileVision is a generic vision framework, which provides functional modules
 *  to make it easier to build vision solutions.
 *  
 *  File: line.hpp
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

#ifndef __agile_vision_graphics_line_hpp__
#define __agile_vision_graphics_line_hpp__

#include "agile_vision/graphics/point2.hpp"
#include "agile_vision/graphics/point3.hpp"
#include "agile_vision/graphics/proxy_combine.hpp"

namespace agv {

    template <class PointType>
    class Line
    {
    public:
        using point_type = PointType;

        void writeTo(detail::ByteWriter& writer)const
        {
            ProxyCombine<point_type, point_type>::writeTo(writer, p1_, p2_);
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
            return ProxyCombine<point_type, point_type>::loadBytes(buffer, size, p1_, p2_);
        }

        void setP1(const point_type& pt){ p1_ = pt; }
        const point_type& p1()const{ return p1_; }
        void setP2(const point_type& pt){ p2_ = pt; }
        const point_type& p2()const{ return p2_; }

        // 线段长度（两端点欧氏距离）。
        double length()const{ return p1_.distance(p2_); }

        Line(const point_type& p1, const point_type& p2)
            :p1_(p1),
            p2_(p2)
        {}

        Line() = default;

    private:
        point_type p1_{};
        point_type p2_{};
    };

    using Line2 = Line<Point2>;
    using Line2f = Line<Point2f>;
    using Line3 = Line<Point3>;
    using Line3f = Line<Point3f>;

}

#endif // __agile_vision_graphics_line_hpp__
