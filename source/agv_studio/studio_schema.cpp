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
                schema.display_name = "Image Capture";
                schema.clsid = "studio.capture";
                schema.sub_prefix = "CAPTURE";
                schema.fields = {
                MakeSelect("camera", "Camera", 0, "CAM 01 / 1280×960", {"CAM 01 / 1280×960", "CAM 02 / 640×480"}),
                MakeSelect("trigger", "Trigger Mode", 0, "Software Trigger", {"Software Trigger", "Hardware Trigger", "Continuous Capture"}),
                MakeRangeInt("exposure", "Exposure Time", 0, 12, 1, 100, 1, "ms"),
                MakeRangeFloat("gain", "Gain", 0, 1, 0.5, 4, 0.1, 1, ""),
                MakeSelect("pixel_format", "Pixel Format", 1, "Mono8", {"Mono8", "Mono16", "RGB8"}),
                MakeRangeInt("contrast", "Contrast", 1, 0, -50, 50, 1, ""),
                MakeSwitch("auto_white_balance", "Auto White Balance", 1, false),
                MakeText("trigger_signal", "Trigger Signal", 2, "DI0 / Rising Edge"),
                MakeText("done_signal", "Capture Done", 2, "DO1 / 20ms"),
                MakeText("camera_address", "Camera Address", 2, "192.168.1.30")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kLocate;
                schema.type_key = "locate";
                schema.display_name = "Template Matching";
                schema.clsid = "studio.locate";
                schema.sub_prefix = "LOCATE";
                schema.fields = {
                MakeTemplate("template_image", "Template Image", 0, "ref_connector.png"),
                MakeRangeFloat("match_threshold", "Match Threshold", 0, 0.85, 0, 1, 0.01, 2, ""),
                MakeRangeFloat("min_score", "Min Score", 0, 0.8, 0, 1, 0.01, 2, ""),
                MakeXywh("search_roi", "Search Region (px)", 0, 120, 80, 400, 240),
                MakeText("rotation_range", "Rotation Range", 0, "-15°  ~  +15°"),
                MakeText("scale_range", "Scale Range", 0, "0.90  ~  1.10"),
                MakeSwitch("subpixel", "Sub-pixel Precision", 0, true),
                MakeRangeInt("max_matches", "Max Matches", 1, 4, 1, 20, 1, ""),
                MakeRangeInt("pyramid_levels", "Pyramid Levels", 1, 3, 1, 8, 1, ""),
                MakeSelect("match_mode", "Match Mode", 1, "High Precision", {"High Speed", "Standard", "High Precision"}),
                MakeSwitch("ignore_occlusion", "Ignore Occlusion", 1, false),
                MakeText("score_output", "Score Output", 2, "REGISTER 4.0"),
                MakeText("position_output", "Position Output", 2, "REGISTER 4.1 / 4.2"),
                MakeText("fail_signal", "Fail Signal", 2, "DO3 / 50ms")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kMeasure;
                schema.type_key = "measure";
                schema.display_name = "Dimension Measurement";
                schema.clsid = "studio.measure";
                schema.sub_prefix = "MEASURE";
                schema.fields = {
                MakeXywh("measure_roi", "Measurement Region (px)", 0, 180, 124, 280, 44),
                MakeSelect("measure_type", "Measurement Type", 0, "Two-point Distance", {"Two-point Distance", "Caliper Width", "Circle Diameter", "Angle"}),
                MakeRangeInt("edge_threshold", "Edge Threshold", 0, 35, 1, 100, 1, ""),
                MakeRangeFloat("calibration", "Calibration Factor", 0, 0.0301, 0.001, 1, 0.0001, 4, "mm/px"),
                MakeSelect("interpolation", "Interpolation", 1, "Sub-pixel", {"Nearest Neighbor", "Bilinear", "Sub-pixel"}),
                MakeRangeInt("filter_window", "Filter Window", 1, 5, 1, 21, 2, "px"),
                MakeSwitch("output_contour", "Output Contour", 1, true),
                MakeText("value_output", "Measurement Output", 2, "REGISTER 4.4"),
                MakeText("upper_limit", "Upper Limit", 2, "12.20 mm"),
                MakeText("lower_limit", "Lower Limit", 2, "11.80 mm")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kDefect;
                schema.type_key = "defect";
                schema.display_name = "Defect Detection";
                schema.clsid = "studio.defect";
                schema.sub_prefix = "DEFECT";
                schema.fields = {
                MakeXywh("defect_roi", "Inspection Region (px)", 0, 316, 120, 40, 44),
                MakeRangeFloat("defect_threshold", "Detection Threshold", 0, 0.72, 0, 1, 0.01, 2, ""),
                MakeRangeInt("min_area", "Min Area", 0, 12, 1, 200, 1, "px"),
                MakeSelect("defect_type", "Defect Type", 0, "Scratch / Missing Pin", {"Scratch / Missing Pin", "Stain", "Deformation", "All"}),
                MakeSwitch("fail_on_defect", "NG on Detect", 0, true),
                MakeRangeInt("morph_kernel", "Morphological Kernel", 1, 3, 1, 15, 2, "px"),
                MakeSwitch("draw_defect_box", "Show Defect Box", 1, true),
                MakeSwitch("save_defect_image", "Save Defect Image", 1, true),
                MakeText("defect_count_output", "Defect Count", 2, "REGISTER 4.6"),
                MakeText("ng_signal", "NG Signal", 2, "DO4 / 100ms"),
                MakeText("save_path", "Save Image", 2, "D:/NG Images/{frame}.png")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kOcr;
                schema.type_key = "ocr";
                schema.display_name = "Character Recognition";
                schema.clsid = "studio.ocr";
                schema.sub_prefix = "OCR";
                schema.fields = {
                MakeXywh("ocr_roi", "OCR Region (px)", 0, 150, 300, 200, 40),
                MakeSelect("charset", "Character Set", 0, "Digits + Uppercase Letters", {"Digits Only", "Digits + Uppercase Letters", "Custom"}),
                MakeRangeFloat("confidence", "Recognition Confidence", 0, 0.9, 0, 1, 0.01, 2, ""),
                MakeSwitch("allow_rotation", "Allow Rotation", 0, false),
                MakeRangeInt("char_height", "Character Height", 1, 22, 8, 80, 1, "px"),
                MakeText("expect_format", "Expected Format", 1, "A####-###"),
                MakeText("result_output", "Recognition Result", 2, "STRING 0"),
                MakeText("compare_template", "Reference Template", 2, "Batch Code Rule")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kLogic;
                schema.type_key = "logic";
                schema.display_name = "Logic Judgment";
                schema.clsid = "studio.logic";
                schema.sub_prefix = "LOGIC";
                schema.fields = {
                MakeSelect(
                    "expression",
                    "Verdict Expression",
                    0,
                    "Locate AND Measure AND Defect",
                    {"All Passed", "Locate AND Measure AND Defect", "Custom Expression"}
                ),
                MakeText("custom_expression", "Custom Expression", 0, "score > 0.85 && defect == 0"),
                MakeSwitch("stop_on_ng", "Stop Line on Any NG", 0, true),
                MakeRangeInt("retry_count", "NG Retry Count", 1, 2, 0, 10, 1, ""),
                MakeSwitch("record_fail_frame", "Record Failed Frames", 1, true),
                MakeText("verdict_output", "Overall Verdict", 2, "REGISTER 4.8"),
                MakeText("plc_handshake", "PLC Handshake", 2, "DO0 / READY")
                };
                list.push_back(std::move(schema));
            }

            {
                ToolSchema schema;
                schema.kind = ToolKind::kOutput;
                schema.type_key = "output";
                schema.display_name = "Result Output";
                schema.clsid = "studio.output";
                schema.sub_prefix = "OUTPUT";
                schema.fields = {
                MakeSelect("output_mode", "Output Method", 0, "PLC + CSV", {"PLC Only", "PLC + CSV", "Database", "TCP Report"}),
                MakeText("csv_path", "CSV Path", 0, "D:/Inspection/result.csv"),
                MakeSwitch("include_image", "Include Image", 0, false),
                MakeSwitch("realtime_upload", "Real-time Upload", 0, true),
                MakeText("plc_address", "PLC Address", 1, "192.168.1.20"),
                MakeRangeInt("timeout", "Timeout", 1, 500, 50, 5000, 50, "ms"),
                MakeText("write_register", "Write Register", 2, "REGISTER 4.0 - 4.9"),
                MakeText("trigger_ack", "Trigger Ack", 2, "DI1")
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
