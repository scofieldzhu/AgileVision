/*
 *   AgileVision smoke test: self-contained, non-interactive checks for the
 *   framework's critical serialization and data-buffer invariants.
 *   Copyright (c) 2023-2024 scofieldzhu
 *
 *   MIT License
 *
 *   Permission is hereby granted, free of charge, to any person obtaining a copy
 *   of this software and associated documentation files (the "Software"), to deal
 *   in the Software without restriction, including without limitation the rights
 *   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *   copies of the Software, and to permit persons to whom the Software is
 *   furnished to do so, subject to the following conditions:
 *
 *   The above copyright notice and this permission notice shall be included in all
 *   copies or substantial portions of the Software.
 *
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *   SOFTWARE.
 */

#include "agile_vision/basic/portable_stream.h"
#include "agile_vision/basic/str_util.h"
#include "agile_vision/core/data_buffer.h"
#include "agile_vision/core/data_spec.h"
#include "agile_vision/core/engine.h"
#include "agile_vision/core/execution_scope.h"
#include "agile_vision/core/global_variable.h"
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/process_run_control.h"
#include "agile_vision/core/relationship_network.h"
#include "agile_vision/core/serialization_frame.h"
#include "agile_vision/core/tool.h"
#include "agile_vision/core/tool_factory.h"
#include "agile_vision/core/tool_metadata.h"
#include "agile_vision/core/topology_codec.h"
#include "agile_vision/graphics/array_x.hpp"
#include "agile_vision/graphics/circle.hpp"
#include "agile_vision/graphics/dict_proxy.hpp"
#include "agile_vision/graphics/line.hpp"
#include "agile_vision/graphics/point_set.hpp"
#include "agile_vision/graphics/rect.hpp"
#include "agile_vision/graphics/roi.hpp"
#include "agile_vision/graphics/text.h"
#include "agile_vision/graphics/vec_proxy.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <future>
#include <thread>
#include <mutex>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

    int stFailures = 0;

    void Check(bool ok, const char* case_name)
    {
        if(!ok){
            std::printf("[FAIL] %s\n", case_name);
            ++stFailures;
        }else{
            std::printf("[ OK ] %s\n", case_name);
        }
        // 崩溃/断言退出时 stdout 可能未刷新，逐条刷新以便定位最后一个通过的用例。
        std::fflush(stdout);
    }

    void TestLineRoundTrip()
    {
        agv::Line2 src(agv::Point2{1, 2}, agv::Point2{3, 4});
        auto bytes = src.serializeToBytes();
        agv::Line2 dst(agv::Point2{0, 0}, agv::Point2{0, 0});
        auto used = dst.loadBytes(bytes.data(), bytes.size());
        const bool size_ok = used == bytes.size();
        const bool p1_ok = dst.p1().x == 1 && dst.p1().y == 2;
        const bool p2_ok = dst.p2().x == 3 && dst.p2().y == 4;
        Check(size_ok && p1_ok && p2_ok, "Line2 serialize/load round-trip");
    }

    void TestPointArithmetic()
    {
        agv::Point2 a{3, 4};
        agv::Point2 b{1, 2};
        const bool sum_ok = (a + b) == agv::Point2{4, 6};
        const bool sub_ok = (a - b) == agv::Point2{2, 2};
        const bool dot_ok = a.dot(b) == 11;
        const bool cross_ok = a.cross(b) == 2;
        const bool len_ok = a.length() == 5.0;
        Check(sum_ok && sub_ok && dot_ok && cross_ok && len_ok, "Point2 arithmetic");
    }

    void TestCircleRoundTrip()
    {
        agv::Circle<int> src(agv::Point2{5, 6}, 7.5f);
        auto bytes = src.serializeToBytes();
        agv::Circle<int> dst(agv::Point2{0, 0}, 0.0f);
        auto used = dst.loadBytes(bytes.data(), bytes.size());
        const bool size_ok = used == bytes.size();
        const bool center_ok = dst.center().x == 5 && dst.center().y == 6;
        const bool radius_ok = dst.radius() == 7.5f;
        Check(size_ok && center_ok && radius_ok, "Circle serialize/load round-trip");
    }

    void TestShapeSemantics()
    {
        agv::Circle<float> circle(agv::Point2f{0.0f, 0.0f}, 2.0f);
        const bool circle_ok = circle.contains(agv::Point2f{1.0f, 1.0f}) && !circle.contains(agv::Point2f{3.0f, 0.0f});
        agv::Rect<int> rect(0, 0, 10, 20, 0.0f);
        const bool rect_ok = rect.contains(agv::Point2{5, 10}) && !rect.contains(agv::Point2{11, 5});
        const bool area_ok = rect.area() == 200.0;
        Check(circle_ok && rect_ok && area_ok, "shape semantics");
    }

    void TestPrimitivesRoundTrip()
    {
        agv::PointSet2 ps;
        ps.add(agv::Point2{1, 1});
        ps.add(agv::Point2{5, 3});
        auto ps_bytes = ps.serializeToBytes();
        agv::PointSet2 ps2;
        auto ps_used = ps2.loadBytes(ps_bytes.data(), ps_bytes.size());
        const bool ps_ok = ps_used == ps_bytes.size() && ps2.size() == 2 && ps2[1].x == 5;
        const bool bounds_ok = ps.bounds().width() == 4 && ps.bounds().height() == 2;

        agv::Text text;
        text.content = "hello";
        text.position = agv::Point2f{1.0f, 2.0f};
        text.font_size = 16.0f;
        auto text_bytes = text.serializeToBytes();
        agv::Text text2;
        auto text_used = text2.loadBytes(text_bytes.data(), text_bytes.size());
        const bool text_ok = text_used == text_bytes.size() && text2.content == "hello" && text2.position.x == 1.0f && text2.font_size == 16.0f;

        agv::Roi<int> roi(agv::Rect<int>(0, 0, 10, 10, 0.0f));
        auto roi_bytes = roi.serializeToBytes();
        agv::Roi<int> roi2;
        auto roi_used = roi2.loadBytes(roi_bytes.data(), roi_bytes.size());
        const bool roi_ok = roi_used == roi_bytes.size() && roi2.contains(agv::Point2{5, 5}) && !roi2.contains(agv::Point2{20, 5});

        Check(ps_ok && bounds_ok && text_ok && roi_ok, "primitives round-trip");
    }

    void TestProxyCombineVariadic()
    {
        agv::Point2 p1{1, 2};
        agv::Point2 p2{3, 4};
        agv::Point2 p3{5, 6};
        using combiner = agv::ProxyCombine<agv::Point2, agv::Point2, agv::Point2>;
        auto bytes = combiner::serializeToBytes(p1, p2, p3);
        agv::Point2 q1;
        agv::Point2 q2;
        agv::Point2 q3;
        auto used = combiner::loadBytes(bytes.data(), bytes.size(), q1, q2, q3);
        const bool ok = used == bytes.size() && q1 == p1 && q2 == p2 && q3 == p3;
        Check(ok, "ProxyCombine variadic (3 proxies)");
    }

    void TestElementProxySmallTypes()
    {
        agv::ElementProxy<bool> flag(true);
        auto flag_bytes = flag.serializeToBytes();
        agv::ElementProxy<bool> flag2;
        auto flag_used = flag2.loadBytes(flag_bytes.data(), flag_bytes.size());
        const bool bool_ok = flag_used == flag_bytes.size() && flag2.element();

        agv::ElementProxy<int16_t> small(int16_t{-1234});
        auto small_bytes = small.serializeToBytes();
        agv::ElementProxy<int16_t> small2;
        auto small_used = small2.loadBytes(small_bytes.data(), small_bytes.size());
        const bool i16_ok = small_used == small_bytes.size() && small2.element() == -1234;

        Check(bool_ok && i16_ok, "ElementProxy small types");
    }

    void TestWriteToSharedBuffer()
    {
        agv::Rect<int> rect(1, 2, 30, 40, 0.0f);
        agv::Circle<float> circle(agv::Point2f{5.0f, 6.0f}, 7.0f);
        agv::Text text;
        text.content = "abc";
        text.position = agv::Point2f{1.0f, 2.0f};

        agv::ByteBuffer buffer;
        agv::detail::ByteWriter writer(buffer);
        rect.writeTo(writer);
        circle.writeTo(writer);
        text.writeTo(writer);

        agv::Rect<int> rect2;
        agv::Circle<float> circle2;
        agv::Text text2;
        size_t offset = 0;
        auto used = rect2.loadBytes(buffer.data() + offset, buffer.size() - offset);
        const bool rect_ok = used > 0 && rect2.width() == 30;
        offset += used;
        used = circle2.loadBytes(buffer.data() + offset, buffer.size() - offset);
        const bool circle_ok = used > 0 && circle2.radius() == 7.0f;
        offset += used;
        used = text2.loadBytes(buffer.data() + offset, buffer.size() - offset);
        const bool text_ok = used > 0 && text2.content == "abc";
        offset += used;
        const bool all_consumed = offset == buffer.size();
        Check(rect_ok && circle_ok && text_ok && all_consumed, "writeTo shared buffer compose");
    }

    void TestDataSpecRoundTrip()
    {
        agv::core::DataSpec src = agv::core::DataSpec::StaticArray(agv::core::DataType::kFloat, 3);
        src.subtype = 9;
        auto bytes = src.serializeToBytes();
        agv::core::DataSpec dst;
        auto used = dst.loadBytes(bytes.data(), bytes.size());
        const bool size_ok = used == bytes.size();
        const bool fields_ok = dst.major_type == agv::core::DataType::kFloat && dst.subtype == 9 && dst.arry_size == 3;
        Check(size_ok && fields_ok, "DataSpec loadBytes writes back members");
    }

    void TestDataBufferStringBound()
    {
        // 定长为 2 的字符串缓冲写入 5 个元素，必须截断而不越界。
        agv::core::DataBuffer buf(agv::core::DataSpec::StaticArray(agv::core::DataType::kString, 2));
        agv::MultiStrings values = {"a", "b", "c", "d", "e"};
        buf.setStringValue(values);
        auto stored = buf.getAllStringValues();
        Check(stored.size() == 2, "DataBuffer fixed-size string write is bounded");
    }

    void TestMalformedVecInput()
    {
        // 只有 count 字段且声明超大元素数的畸形输入必须被拒绝（返回 0），不得超大分配。
        unsigned int huge_count = 0xFFFFFFFFu;
        agv::ByteBuffer malformed(sizeof(huge_count), agv::Byte{0});
        std::memcpy(malformed.data(), &huge_count, sizeof(huge_count));
        agv::VecProxy<int> proxy;
        auto used = proxy.loadBytes(malformed.data(), malformed.size());
        Check(used == 0, "VecProxy rejects malformed oversized count");
    }


    bool ExerciseMalformedMutations(agv::ByteBuffer seed, auto&& load, unsigned int rounds, std::mt19937& rng)
    {
        for(unsigned int round = 0; round < rounds; ++round){
            agv::ByteBuffer mutated = seed;
            const auto operation = rng() % 4;
            if(operation <= 1 && !mutated.empty()){
                const auto index = rng() % mutated.size();
                mutated[index] ^= static_cast<agv::Byte>(1u << (rng() % 8));
            }else if(operation == 2){
                mutated.resize(seed.empty() ? 0 : rng() % (mutated.size() + 1));
            }else{
                mutated.push_back(static_cast<agv::Byte>(rng() & 0xFF));
            }
            if(load(mutated) > mutated.size()){
                return false;
            }
            if((round % 37) == 0){
                agv::ByteBuffer random_bytes(rng() % 32);
                for(auto& byte : random_bytes){
                    byte = static_cast<agv::Byte>(rng() & 0xFF);
                }
                if(load(random_bytes) > random_bytes.size()){
                    return false;
                }
            }
        }
        return true;
    }

    void TestMalformedInputMutationFuzz()
    {
        std::mt19937 rng(20261219u);
        const auto spec_seed = agv::core::DataSpec::StaticArray(agv::core::DataType::kFloat, 3).serializeToBytes();
        agv::core::DataSpec spec_target;
        Check(ExerciseMalformedMutations(spec_seed, [&spec_target](const agv::ByteBuffer& b){
            return spec_target.loadBytes(b.data(), b.size());
        }, 200, rng), "DataSpec malformed mutation fuzz stays bounded");

        agv::core::DataBuffer int_seed_buffer(agv::core::DataSpec::StaticArray(agv::core::DataType::kInt, 2));
        int_seed_buffer.setIntValue(17, 0);
        int_seed_buffer.setIntValue(-3, 1);
        const auto int_seed = int_seed_buffer.serializeToBytes();
        agv::core::DataBuffer int_target(agv::core::DataSpec::StaticArray(agv::core::DataType::kInt, 2));
        Check(ExerciseMalformedMutations(int_seed, [&int_target](const agv::ByteBuffer& b){
            return int_target.loadBytes(b.data(), b.size());
        }, 250, rng), "DataBuffer int malformed mutation fuzz stays bounded");

        agv::core::DataBuffer str_seed_buffer(agv::core::DataSpec::StaticArray(agv::core::DataType::kString, 2));
        str_seed_buffer.setStringValue("alpha", 0);
        str_seed_buffer.setStringValue("beta", 1);
        const auto str_seed = str_seed_buffer.serializeToBytes();
        agv::core::DataBuffer str_target(agv::core::DataSpec::StaticArray(agv::core::DataType::kString, 2));
        Check(ExerciseMalformedMutations(str_seed, [&str_target](const agv::ByteBuffer& b){
            return str_target.loadBytes(b.data(), b.size());
        }, 250, rng), "DataBuffer string malformed mutation fuzz stays bounded");

        agv::ImageData image{};
        image.width = 2;
        image.height = 2;
        image.pixel_format = static_cast<uint16_t>(agv::PixelFormat::kRGB888);
        image.plane_count = 1;
        image.planes[0] = agv::ImagePlane{nullptr, 6, 12};
        agv::core::DataBuffer image_seed_buffer(agv::core::DataSpec::StaticArray(agv::core::DataType::kImage, 1));
        image_seed_buffer.setImageValue(image);
        const auto image_seed = image_seed_buffer.serializeToBytes();
        agv::core::DataBuffer image_target(agv::core::DataSpec::StaticArray(agv::core::DataType::kImage, 1));
        Check(ExerciseMalformedMutations(image_seed, [&image_target](const agv::ByteBuffer& b){
            return image_target.loadBytes(b.data(), b.size());
        }, 200, rng), "DataBuffer image malformed mutation fuzz stays bounded");

        agv::core::GlobalVariable var_seed_source(agv::core::GlobalVariable::DT_STRING);
        var_seed_source.setString("mutation-fuzz");
        const auto var_seed = var_seed_source.serializeToBytes();
        agv::core::GlobalVariable var_target(agv::core::GlobalVariable::DT_INT);
        Check(ExerciseMalformedMutations(var_seed, [&var_target](const agv::ByteBuffer& b){
            return var_target.loadBytes(b.data(), b.size());
        }, 200, rng), "GlobalVariable malformed mutation fuzz stays bounded");

        agv::core::Process process_seed("mutation-fuzz-seed");
        const auto process_seed_bytes = process_seed.serializeToBytes();
        agv::core::Process process_target("mutation-fuzz-target");
        Check(ExerciseMalformedMutations(process_seed_bytes, [&process_target](const agv::ByteBuffer& b){
            return process_target.loadBytes(b.data(), b.size());
        }, 200, rng), "Process malformed mutation fuzz stays bounded");
    }

    void TestGlobalVariableRoundTrip()
    {
        agv::core::GlobalVariable int_var(agv::core::GlobalVariable::DT_INT);
        int_var.setInt(20261125);
        auto int_bytes = int_var.serializeToBytes();
        agv::core::GlobalVariable int_dst(agv::core::GlobalVariable::DT_BOOLEAN);
        auto int_used = int_dst.loadBytes(int_bytes.data(), int_bytes.size());
        const bool int_ok = int_used == int_bytes.size() && int_dst.getIntValue() == 20261125;
        Check(int_ok, "GlobalVariable int serialize/load round-trip");

        agv::core::GlobalVariable str_var(agv::core::GlobalVariable::DT_STRING);
        str_var.setString("agile-vision");
        auto str_bytes = str_var.serializeToBytes();
        agv::core::GlobalVariable str_dst(agv::core::GlobalVariable::DT_INT);
        auto str_used = str_dst.loadBytes(str_bytes.data(), str_bytes.size());
        const bool str_ok = str_used == str_bytes.size() && str_dst.getStringValue() == "agile-vision";
        Check(str_ok, "GlobalVariable string serialize/load round-trip");

        agv::core::GlobalVariable bool_var(agv::core::GlobalVariable::DT_BOOLEAN);
        bool_var.setBool(true);
        auto bool_bytes = bool_var.serializeToBytes();
        agv::core::GlobalVariable bool_dst(agv::core::GlobalVariable::DT_FLOAT);
        auto bool_used = bool_dst.loadBytes(bool_bytes.data(), bool_bytes.size());
        const bool bool_ok = bool_used == bool_bytes.size() && bool_dst.getBoolValue() == true;
        Check(bool_ok, "GlobalVariable bool serialize/load round-trip");

        agv::core::GlobalVariable empty_var(agv::core::GlobalVariable::DT_FLOAT);
        const bool empty_ok = !empty_var.getFloatValue().has_value();
        Check(empty_ok, "GlobalVariable getter returns nullopt when value not set");
    }

    void TestGlobalVariableMalformed()
    {
        const unsigned int bad_type = 99;
        agv::ByteBuffer bad(sizeof(bad_type), agv::Byte{0});
        std::memcpy(bad.data(), &bad_type, sizeof(bad_type));
        agv::core::GlobalVariable var(agv::core::GlobalVariable::DT_INT);
        Check(var.loadBytes(bad.data(), bad.size()) == 0, "GlobalVariable rejects invalid data type");
        Check(var.loadBytes(bad.data(), 0) == 0, "GlobalVariable rejects truncated header");
        Check(var.loadBytes(nullptr, bad.size()) == 0, "GlobalVariable rejects null buffer");
    }

    // 可控结果的测试工具：记录执行次数，用于验证失败工具之后的工具仍会执行。
}

int main()
{
    TestLineRoundTrip();
    TestPointArithmetic();
    TestCircleRoundTrip();
    TestShapeSemantics();
    TestPrimitivesRoundTrip();
    TestProxyCombineVariadic();
    TestElementProxySmallTypes();
    TestWriteToSharedBuffer();
    TestDataSpecRoundTrip();
    TestDataBufferStringBound();
    TestMalformedVecInput();
    TestMalformedInputMutationFuzz();
    TestGlobalVariableRoundTrip();
    TestGlobalVariableMalformed();
    if(stFailures != 0){
        std::printf("BASIC TEST FAILED: %d case(s)\n", stFailures);
        return 1;
    }
    std::printf("BASIC TEST PASSED\n");
    return 0;
}
