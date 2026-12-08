/* 
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: point_set.hpp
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

#ifndef __agile_vision_graphics_point_set_hpp__
#define __agile_vision_graphics_point_set_hpp__

#include <cassert>
#include <cstddef>
#include <vector>
#include "agile_vision/graphics/graphics_typedef.h"
#include "agile_vision/graphics/rect.hpp"
#include "agile_vision/graphics/vec_proxy.hpp"

namespace agv {

    // 有序点集：可表示点云、折线或闭合多边形顶点；序列化复用 VECP 帧。
    template <class PointType>
    class PointSet
    {
    public:
        using point_type = PointType;
        using value_type = typename PointType::value_type;
        using container_type = std::vector<PointType>;

        void writeTo(detail::ByteWriter& writer)const
        {
            VecProxy<point_type>::writeTo(writer, points_);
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
            return VecProxy<point_type>::loadBytes(points_, buffer, size);
        }

        size_t size()const{ return points_.size(); }
        bool empty()const{ return points_.empty(); }

        const point_type& operator[](size_t idx)const
        {
            assert(idx < points_.size());
            return points_[idx];
        }

        void add(const point_type& pt){ points_.push_back(pt); }
        void clear(){ points_.clear(); }

        const container_type& points()const{ return points_; }
        container_type& mutablePoints(){ return points_; }

        // 点集包围盒；空集返回零矩形。
        Rect<value_type> bounds()const
        {
            if(points_.empty()){
                return Rect<value_type>{};
            }
            value_type min_x = points_[0].x;
            value_type max_x = points_[0].x;
            value_type min_y = points_[0].y;
            value_type max_y = points_[0].y;
            for(const auto& p : points_){
                if(p.x < min_x){ min_x = p.x; }
                if(p.x > max_x){ max_x = p.x; }
                if(p.y < min_y){ min_y = p.y; }
                if(p.y > max_y){ max_y = p.y; }
            }
            return Rect<value_type>(min_x, min_y, max_x - min_x, max_y - min_y, 0.0f);
        }

    private:
        container_type points_;
    };

    using PointSet2 = PointSet<Point2>;
    using PointSet2f = PointSet<Point2f>;
    using PointSet3 = PointSet<Point3>;
    using PointSet3f = PointSet<Point3f>;

}

#endif // __agile_vision_graphics_point_set_hpp__
