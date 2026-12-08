/* 
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: roi.hpp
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

#ifndef __agile_vision_graphics_roi_hpp__
#define __agile_vision_graphics_roi_hpp__

#include <cstddef>
#include <cstdint>
#include "agile_vision/basic/basic_typedef.h"
#include "agile_vision/basic/portable_stream.h"
#include "agile_vision/graphics/graphics_typedef.h"
#include "agile_vision/graphics/rect.hpp"
#include "agile_vision/graphics/point_set.hpp"

namespace agv {

    // 感兴趣区域：矩形或多边形（顶点序列），用于 GUI 上标注区域。
    template <typename T>
    class Roi
    {
    public:
        enum class Kind { kRect, kPolygon };

        using value_type = T;
        using point_type = Point2D<value_type>;
        using polygon_type = PointSet<point_type>;

        Roi() = default;

        explicit Roi(const Rect<value_type>& rect)
            :kind_(Kind::kRect),
            rect_(rect)
        {}

        explicit Roi(const polygon_type& polygon)
            :kind_(Kind::kPolygon),
            polygon_(polygon)
        {}

        Kind kind()const{ return kind_; }

        void setRect(const Rect<value_type>& rect)
        {
            kind_ = Kind::kRect;
            rect_ = rect;
        }
        const Rect<value_type>& rect()const{ return rect_; }

        void setPolygon(const polygon_type& polygon)
        {
            kind_ = Kind::kPolygon;
            polygon_ = polygon;
        }
        const polygon_type& polygon()const{ return polygon_; }

        // 包围盒：矩形直接返回自身，多边形返回顶点包围盒。
        Rect<value_type> bounds()const
        {
            if(kind_ == Kind::kRect){
                return rect_;
            }
            return polygon_.bounds();
        }

        // 点是否在区域内：矩形用 Rect::contains，多边形用射线法。
        bool contains(const point_type& pt)const
        {
            if(kind_ == Kind::kRect){
                return rect_.contains(pt);
            }
            return polygonContains(pt);
        }

        void writeTo(detail::ByteWriter& writer)const
        {
            const auto start = writer.beginFrame(detail::kRoiMagic);
            detail::WriteU8(writer.buffer(), static_cast<uint8_t>(kind_));
            if(kind_ == Kind::kRect){
                rect_.writeTo(writer);
            }else{
                polygon_.writeTo(writer);
            }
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
            if(!detail::ReadFramedBytes(buffer, size, detail::kRoiMagic, payload, payload_size)){
                return 0;
            }
            ConsBytePtr cur = payload;
            size_t left = payload_size;
            uint8_t kind = 0;
            if(!detail::ReadU8(cur, left, kind)){
                return 0;
            }
            if(kind == static_cast<uint8_t>(Kind::kRect)){
                Rect<value_type> r;
                auto used = r.loadBytes(cur, left);
                if(used == 0 || used > left){
                    return 0;
                }
                cur += used;
                left -= used;
                rect_ = r;
                kind_ = Kind::kRect;
            }else if(kind == static_cast<uint8_t>(Kind::kPolygon)){
                polygon_type ps;
                auto used = ps.loadBytes(cur, left);
                if(used == 0 || used > left){
                    return 0;
                }
                cur += used;
                left -= used;
                polygon_ = ps;
                kind_ = Kind::kPolygon;
            }else{
                return 0;
            }
            if(left != 0){
                return 0;
            }
            return detail::kPortableHeaderSize + payload_size;
        }

    private:
        // 射线法判断点是否在多边形内；顶点少于 3 个视为不在内部。
        bool polygonContains(const point_type& pt)const
        {
            const auto& pts = polygon_.points();
            if(pts.size() < 3){
                return false;
            }
            bool inside = false;
            for(size_t i = 0, j = pts.size() - 1; i < pts.size(); j = i++){
                const double xi = static_cast<double>(pts[i].x);
                const double yi = static_cast<double>(pts[i].y);
                const double xj = static_cast<double>(pts[j].x);
                const double yj = static_cast<double>(pts[j].y);
                const double x = static_cast<double>(pt.x);
                const double y = static_cast<double>(pt.y);
                if(((yi > y) != (yj > y)) && (x < (xj - xi) * (y - yi) / (yj - yi) + xi)){
                    inside = !inside;
                }
            }
            return inside;
        }

        Kind kind_ = Kind::kRect;
        Rect<value_type> rect_{};
        polygon_type polygon_{};
    };

    using Roi2 = Roi<int>;
    using Roi2f = Roi<float>;

}

#endif // __agile_vision_graphics_roi_hpp__
