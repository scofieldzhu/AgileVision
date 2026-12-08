/* 
 *  Ratel is a application framework, which provides some convenient librarys
 *  for for those c++ developers pursuing fast-developement.
 *  
 *  File: graphics_typedef.h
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

#ifndef __agile_vision_graphics_typedef_h__
#define __agile_vision_graphics_typedef_h__

#include <cmath>
#include <type_traits>
#include "agile_vision/basic/basic_typedef.h"
#include "agile_vision/basic/portable_stream.h"

namespace agv {

    constexpr double kPi = 3.14159265358979323846;

    // 二维点：值语义 + 向量运算；序列化沿用 ARRX 帧（2 个标量，小端）。
    template <typename T>
    struct Point2D
    {
        static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type!");
        using value_type = T;
        T x{};
        T y{};

        void writeTo(detail::ByteWriter& writer)const
        {
            const auto start = writer.beginFrame(detail::kArrayXMagic);
            auto& out = writer.buffer();
            detail::WriteScalar(out, x);
            detail::WriteScalar(out, y);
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
            if(!detail::ReadFramedBytes(buffer, size, detail::kArrayXMagic, payload, payload_size)){
                return 0;
            }
            ConsBytePtr cur = payload;
            size_t left = payload_size;
            T lx{};
            T ly{};
            if(!detail::ReadScalar(cur, left, lx) || !detail::ReadScalar(cur, left, ly) || left != 0){
                return 0;
            }
            x = lx;
            y = ly;
            return detail::kPortableHeaderSize + payload_size;
        }

        Point2D operator+(const Point2D& o)const{ return {x + o.x, y + o.y}; }
        Point2D operator-(const Point2D& o)const{ return {x - o.x, y - o.y}; }
        Point2D operator-()const{ return {-x, -y}; }
        Point2D& operator+=(const Point2D& o)
        {
            x += o.x;
            y += o.y;
            return *this;
        }

        Point2D& operator-=(const Point2D& o)
        {
            x -= o.x;
            y -= o.y;
            return *this;
        }
        bool operator==(const Point2D&)const = default;

        T dot(const Point2D& o)const{ return x * o.x + y * o.y; }
        T cross(const Point2D& o)const{ return x * o.y - y * o.x; }
        double lengthSquared()const{ return static_cast<double>(x) * x + static_cast<double>(y) * y; }
        double length()const{ return std::sqrt(lengthSquared()); }
        double distance(const Point2D& o)const{ return (*this - o).length(); }
    };

    // 三维点。
    template <typename T>
    struct Point3D
    {
        static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type!");
        using value_type = T;
        T x{};
        T y{};
        T z{};

        void writeTo(detail::ByteWriter& writer)const
        {
            const auto start = writer.beginFrame(detail::kArrayXMagic);
            auto& out = writer.buffer();
            detail::WriteScalar(out, x);
            detail::WriteScalar(out, y);
            detail::WriteScalar(out, z);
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
            if(!detail::ReadFramedBytes(buffer, size, detail::kArrayXMagic, payload, payload_size)){
                return 0;
            }
            ConsBytePtr cur = payload;
            size_t left = payload_size;
            T lx{};
            T ly{};
            T lz{};
            if(!detail::ReadScalar(cur, left, lx) || !detail::ReadScalar(cur, left, ly) || !detail::ReadScalar(cur, left, lz) || left != 0){
                return 0;
            }
            x = lx;
            y = ly;
            z = lz;
            return detail::kPortableHeaderSize + payload_size;
        }

        Point3D operator+(const Point3D& o)const{ return {x + o.x, y + o.y, z + o.z}; }
        Point3D operator-(const Point3D& o)const{ return {x - o.x, y - o.y, z - o.z}; }
        Point3D operator-()const{ return {-x, -y, -z}; }
        Point3D& operator+=(const Point3D& o)
        {
            x += o.x;
            y += o.y;
            z += o.z;
            return *this;
        }

        Point3D& operator-=(const Point3D& o)
        {
            x -= o.x;
            y -= o.y;
            z -= o.z;
            return *this;
        }
        bool operator==(const Point3D&)const = default;

        T dot(const Point3D& o)const{ return x * o.x + y * o.y + z * o.z; }
        Point3D cross(const Point3D& o)const{ return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
        double lengthSquared()const{ return static_cast<double>(x) * x + static_cast<double>(y) * y + static_cast<double>(z) * z; }
        double length()const{ return std::sqrt(lengthSquared()); }
        double distance(const Point3D& o)const{ return (*this - o).length(); }
    };

    using Point2 = Point2D<int>;
    using Point2f = Point2D<float>;
    using Point3 = Point3D<int>;
    using Point3f = Point3D<float>;

}

#endif // __agile_vision_graphics_typedef_h__
