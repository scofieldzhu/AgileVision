/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: studio_pins.h
 *   Copyright (c) 2024-2024 scofieldzhu
 *
 *   MIT License
 */

#ifndef __studio_pins_h__
#define __studio_pins_h__

#include <vector>
#include "studio_schema.h"

namespace agv::studio {

    /// @brief 画布引脚的语义类型；image 与 data 分别映射为 DataSpec::SingleImage/SingleFloat。
    enum class StudioPinType
    {
        kImage = 0,
        kData
    };

    /// @brief 一类工具的引脚静态描述。key 同时是框架 PinKey，label 是画布显示名。
    struct StudioPinDef
    {
        const char* key;
        const char* label;
        StudioPinType type;
    };

    struct StudioToolPins
    {
        std::vector<StudioPinDef> inputs;
        std::vector<StudioPinDef> outputs;
    };

    /// @brief 画布工具类型的引脚表，顺序即节点上的行顺序。
    const StudioToolPins& PinsFor(ToolKind kind);

}

#endif
