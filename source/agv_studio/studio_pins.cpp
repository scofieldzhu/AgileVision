/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: studio_pins.cpp
 *   Copyright (c) 2024-2024 scofieldzhu
 *
 *   MIT License
 */

#include "studio_pins.h"

namespace agv::studio {

    const StudioToolPins& PinsFor(ToolKind kind)
    {
        static const StudioToolPins kCapture{{}, {{"out", "图像", StudioPinType::kImage}}};
        static const StudioToolPins kLocate{{{"img", "图像", StudioPinType::kImage}}, {{"out", "匹配结果", StudioPinType::kData}}};
        static const StudioToolPins kMeasure{{{"img", "图像", StudioPinType::kImage}}, {{"out", "测量值", StudioPinType::kData}}};
        static const StudioToolPins kDefect{{{"img", "图像", StudioPinType::kImage}}, {{"out", "缺陷结果", StudioPinType::kData}}};
        static const StudioToolPins kOcr{{{"img", "图像", StudioPinType::kImage}}, {{"out", "字符", StudioPinType::kData}}};
        static const StudioToolPins kLogic{
            {{"a", "条件 A", StudioPinType::kData}, {"b", "条件 B", StudioPinType::kData}, {"c", "条件 C", StudioPinType::kData}},
            {{"out", "判定", StudioPinType::kData}}
        };
        static const StudioToolPins kOutput{
            {{"trig", "触发", StudioPinType::kData}, {"data", "数据", StudioPinType::kData}},
            {}
        };
        switch(kind){
            case ToolKind::kCapture: return kCapture;
            case ToolKind::kLocate: return kLocate;
            case ToolKind::kMeasure: return kMeasure;
            case ToolKind::kDefect: return kDefect;
            case ToolKind::kOcr: return kOcr;
            case ToolKind::kLogic: return kLogic;
            case ToolKind::kOutput: return kOutput;
        }
        return kCapture;
    }

}
