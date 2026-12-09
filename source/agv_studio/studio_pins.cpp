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
        static const StudioToolPins kCapture{{}, {{"out", "Image", StudioPinType::kImage}}};
        static const StudioToolPins kLocate{{{"img", "Image", StudioPinType::kImage}}, {{"out", "Match Result", StudioPinType::kData}}};
        static const StudioToolPins kMeasure{{{"img", "Image", StudioPinType::kImage}}, {{"out", "Measurement", StudioPinType::kData}}};
        static const StudioToolPins kDefect{{{"img", "Image", StudioPinType::kImage}}, {{"out", "Defect Result", StudioPinType::kData}}};
        static const StudioToolPins kOcr{{{"img", "Image", StudioPinType::kImage}}, {{"out", "Character", StudioPinType::kData}}};
        static const StudioToolPins kLogic{
            {{"a", "Condition A", StudioPinType::kData}, {"b", "Condition B", StudioPinType::kData}, {"c", "Condition C", StudioPinType::kData}},
            {{"out", "Verdict", StudioPinType::kData}}
        };
        static const StudioToolPins kOutput{
            {{"trig", "Trigger", StudioPinType::kData}, {"data", "Data", StudioPinType::kData}},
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
