/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_schema.cpp  
 *   Copyright (c) 2024-2024 scofieldzhu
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

#include "studio_schema.h"

using agv::core::DataType;

namespace agv::studio {

    namespace
    {
        ParamField MakeRangeInt(const char* key, const char* label, int tab, int def, int min_value, int max_value, int step, const char* unit)
        {
            ParamField f;
            f.key = key;
            f.label = label;
            f.editor = EditorKind::kRange;
            f.tab = tab;
            f.type = DataType::kInt;
            f.default_int = def;
            f.min_value = min_value;
            f.max_value = max_value;
            f.step = step;
            f.decimals = 0;
            f.unit = unit;
            return f;
        }

        ParamField MakeRangeFloat(const char* key, const char* label, int tab, double def, double min_value, double max_value,
            double step, int decimals, const char* unit)
        {
            ParamField f;
            f.key = key;
            f.label = label;
            f.editor = EditorKind::kRange;
            f.tab = tab;
            f.type = DataType::kFloat;
            f.default_float = def;
            f.min_value = min_value;
            f.max_value = max_value;
            f.step = step;
            f.decimals = decimals;
            f.unit = unit;
            return f;
        }

        ParamField MakeSelect(const char* key, const char* label, int tab, const char* def, std::vector<std::string> options)
        {
            ParamField f;
            f.key = key;
            f.label = label;
            f.editor = EditorKind::kSelect;
            f.tab = tab;
            f.type = DataType::kString;
            f.default_string = def;
            f.options = std::move(options);
            return f;
        }

        ParamField MakeText(const char* key, const char* label, int tab, const char* def)
        {
            ParamField f;
            f.key = key;
            f.label = label;
            f.editor = EditorKind::kText;
            f.tab = tab;
            f.type = DataType::kString;
            f.default_string = def;
            return f;
        }

        ParamField MakeTemplate(const char* key, const char* label, int tab, const char* def)
        {
            ParamField f = MakeText(key, label, tab, def);
            f.editor = EditorKind::kTemplate;
            return f;
        }

        ParamField MakeSwitch(const char* key, const char* label, int tab, bool def)
        {
            ParamField f;
            f.key = key;
            f.label = label;
            f.editor = EditorKind::kSwitch;
            f.tab = tab;
            f.type = DataType::kBool;
            f.default_bool = def;
            return f;
        }

        ParamField MakeXywh(const char* key, const char* label, int tab, int x, int y, int w, int h)
        {
            ParamField f;
            f.key = key;
            f.label = label;
            f.editor = EditorKind::kXywh;
            f.tab = tab;
            f.type = DataType::kInt;
            f.xywh = {x, y, w, h};
            return f;
        }

        std::vector<ToolSchema> BuildSchemas()
        {
            std::vector<ToolSchema> list;
            list.reserve(7);

            {
                ToolSchema schema;
                schema.kind = ToolKind::kCapture;
                schema.type_key = "capture";
                schema.display_name = "图像采集";
                schema.clsid = "studio.capture";
                schema.sub_prefix = "CAPTURE";
                schema.fields = {
                MakeSelect("camera", "相机", 0, "CAM 01 / 1280×960", {"CAM 01 / 1280×960", "CAM 02 / 640×480"}),
                MakeSelect("trigger", "触发模式", 0, "软件触发", {"软件触发", "硬件触发", "连续采集"}),
                MakeRangeInt("exposure", "曝光时间", 0, 12, 1, 100, 1, "ms"),
                MakeRangeFloat("gain", "增益", 0, 1, 0.5, 4, 0.1, 1, ""),
                MakeSelect("pixel_format", "像素格式", 1, "Mono8", {"Mono8", "Mono16", "RGB8"}),
                MakeRangeInt("contrast", "对比度", 1, 0, -50, 50, 1, ""),
                MakeSwitch("auto_white_balance", "自动白平衡", 1, false),
                MakeText("trigger_signal", "触发信号", 2, "DI0 / 上升沿"),
                MakeText("done_signal", "采集完成", 2, "DO1 / 20ms"),
                MakeText("camera_address", "相机地址", 2, "192.168.1.30")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kLocate;
                schema.type_key = "locate";
                schema.display_name = "模板匹配";
                schema.clsid = "studio.locate";
                schema.sub_prefix = "LOCATE";
                schema.fields = {
                MakeTemplate("template_image", "模板图像", 0, "ref_connector.png"),
                MakeRangeFloat("match_threshold", "匹配阈值", 0, 0.85, 0, 1, 0.01, 2, ""),
                MakeRangeFloat("min_score", "最小得分", 0, 0.8, 0, 1, 0.01, 2, ""),
                MakeXywh("search_roi", "搜索区域（像素）", 0, 120, 80, 400, 240),
                MakeText("rotation_range", "旋转范围", 0, "-15°  ~  +15°"),
                MakeText("scale_range", "缩放范围", 0, "0.90  ~  1.10"),
                MakeSwitch("subpixel", "亚像素精度", 0, true),
                MakeRangeInt("max_matches", "最大匹配数", 1, 4, 1, 20, 1, ""),
                MakeRangeInt("pyramid_levels", "金字塔层数", 1, 3, 1, 8, 1, ""),
                MakeSelect("match_mode", "匹配模式", 1, "高精度", {"高速", "标准", "高精度"}),
                MakeSwitch("ignore_occlusion", "忽略遮挡", 1, false),
                MakeText("score_output", "得分输出", 2, "REGISTER 4.0"),
                MakeText("position_output", "位置输出", 2, "REGISTER 4.1 / 4.2"),
                MakeText("fail_signal", "失败信号", 2, "DO3 / 50ms")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kMeasure;
                schema.type_key = "measure";
                schema.display_name = "尺寸测量";
                schema.clsid = "studio.measure";
                schema.sub_prefix = "MEASURE";
                schema.fields = {
                MakeXywh("measure_roi", "测量区域（像素）", 0, 180, 124, 280, 44),
                MakeSelect("measure_type", "测量类型", 0, "两点间距", {"两点间距", "卡尺宽度", "圆直径", "角度"}),
                MakeRangeInt("edge_threshold", "边缘阈值", 0, 35, 1, 100, 1, ""),
                MakeRangeFloat("calibration", "标定系数", 0, 0.0301, 0.001, 1, 0.0001, 4, "mm/px"),
                MakeSelect("interpolation", "插值方式", 1, "亚像素", {"最近邻", "双线性", "亚像素"}),
                MakeRangeInt("filter_window", "滤波窗口", 1, 5, 1, 21, 2, "px"),
                MakeSwitch("output_contour", "输出轮廓", 1, true),
                MakeText("value_output", "测量值输出", 2, "REGISTER 4.4"),
                MakeText("upper_limit", "上限", 2, "12.20 mm"),
                MakeText("lower_limit", "下限", 2, "11.80 mm")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kDefect;
                schema.type_key = "defect";
                schema.display_name = "缺陷检测";
                schema.clsid = "studio.defect";
                schema.sub_prefix = "DEFECT";
                schema.fields = {
                MakeXywh("defect_roi", "检测区域（像素）", 0, 316, 120, 40, 44),
                MakeRangeFloat("defect_threshold", "检测阈值", 0, 0.72, 0, 1, 0.01, 2, ""),
                MakeRangeInt("min_area", "最小面积", 0, 12, 1, 200, 1, "px"),
                MakeSelect("defect_type", "缺陷类型", 0, "划痕 / 缺针", {"划痕 / 缺针", "污渍", "变形", "全部"}),
                MakeSwitch("fail_on_defect", "检出即 NG", 0, true),
                MakeRangeInt("morph_kernel", "形态学核", 1, 3, 1, 15, 2, "px"),
                MakeSwitch("draw_defect_box", "显示缺陷框", 1, true),
                MakeSwitch("save_defect_image", "保存缺陷图", 1, true),
                MakeText("defect_count_output", "缺陷数量", 2, "REGISTER 4.6"),
                MakeText("ng_signal", "NG 信号", 2, "DO4 / 100ms"),
                MakeText("save_path", "图片存盘", 2, "D:/NG Images/{frame}.png")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kOcr;
                schema.type_key = "ocr";
                schema.display_name = "字符识别";
                schema.clsid = "studio.ocr";
                schema.sub_prefix = "OCR";
                schema.fields = {
                MakeXywh("ocr_roi", "识别区域（像素）", 0, 150, 300, 200, 40),
                MakeSelect("charset", "字符库", 0, "数字 + 大写字母", {"仅数字", "数字 + 大写字母", "自定义"}),
                MakeRangeFloat("confidence", "识别置信度", 0, 0.9, 0, 1, 0.01, 2, ""),
                MakeSwitch("allow_rotation", "允许旋转", 0, false),
                MakeRangeInt("char_height", "字符高度", 1, 22, 8, 80, 1, "px"),
                MakeText("expect_format", "期望格式", 1, "A####-###"),
                MakeText("result_output", "识别结果", 2, "STRING 0"),
                MakeText("compare_template", "比对模板", 2, "批次码规则")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kLogic;
                schema.type_key = "logic";
                schema.display_name = "逻辑判断";
                schema.clsid = "studio.logic";
                schema.sub_prefix = "LOGIC";
                schema.fields = {
                MakeSelect("expression", "判定表达式", 0, "定位 AND 测量 AND 缺陷", {"全部通过", "定位 AND 测量 AND 缺陷", "自定义表达式"}),
                MakeText("custom_expression", "自定义表达式", 0, "score > 0.85 && defect == 0"),
                MakeSwitch("stop_on_ng", "任一 NG 即停线", 0, true),
                MakeRangeInt("retry_count", "NG 重试次数", 1, 2, 0, 10, 1, ""),
                MakeSwitch("record_fail_frame", "记录失败帧", 1, true),
                MakeText("verdict_output", "综合判定", 2, "REGISTER 4.8"),
                MakeText("plc_handshake", "PLC 握手", 2, "DO0 / READY")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kOutput;
                schema.type_key = "output";
                schema.display_name = "结果输出";
                schema.clsid = "studio.output";
                schema.sub_prefix = "OUTPUT";
                schema.fields = {
                MakeSelect("output_mode", "输出方式", 0, "PLC + CSV", {"仅 PLC", "PLC + CSV", "数据库", "TCP 上报"}),
                MakeText("csv_path", "CSV 路径", 0, "D:/Inspection/result.csv"),
                MakeSwitch("include_image", "包含图像", 0, false),
                MakeSwitch("realtime_upload", "实时上传", 0, true),
                MakeText("plc_address", "PLC 地址", 1, "192.168.1.20"),
                MakeRangeInt("timeout", "超时时间", 1, 500, 50, 5000, 50, "ms"),
                MakeText("write_register", "写入寄存器", 2, "REGISTER 4.0 - 4.9"),
                MakeText("trigger_ack", "触发确认", 2, "DI1")
                };
                list.push_back(std::move(schema));
            }
            return list;
        }
    }

    const std::vector<ToolSchema>& ToolSchemas()
    {
        static const std::vector<ToolSchema> kSchemas = BuildSchemas();
        return kSchemas;
    }

    const ToolSchema* FindSchema(ToolKind kind)
    {
        for(const auto& schema : ToolSchemas()){
            if(schema.kind == kind){
                return &schema;
            }
        }
        return nullptr;
    }

    const ToolSchema* FindSchemaByType(const std::string& type_key)
    {
        for(const auto& schema : ToolSchemas()){
            if(schema.type_key == type_key){
                return &schema;
            }
        }
        return nullptr;
    }

    const ToolSchema* FindSchemaByClsid(const std::string& clsid)
    {
        for(const auto& schema : ToolSchemas()){
            if(schema.clsid == clsid){
                return &schema;
            }
        }
        return nullptr;
    }


}
