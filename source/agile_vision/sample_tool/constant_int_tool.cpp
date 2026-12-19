/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: constant_int_tool.cpp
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
 
#include "constant_int_tool.h"
#include "agile_vision/basic/log_service.h"

namespace agv::sample {

    using namespace agv::core;

    ConstantIntTool::ConstantIntTool(const std::string& iid)
        : Tool(iid)
    {
        setName("Constant Int Tool");
        declareSourcePins({{kOutKey, DataSpec::SingleInt(), "Value"}});
        declareProperty(kValueKey, DataSpec::SingleInt(), "Constant value", 7);
        // 校验归子类：值必须非负；拒绝后属性保持原值。
        setPropertyValidator(
            [](const PinKey& key, const PropertyValue& value){
                if(key != kValueKey){
                    return true;
                }
                return value.type != DataType::kInt || value.int_value >= 0;
            }
        );
    }

    ConstantIntTool::~ConstantIntTool()
    {
    }

    std::string ConstantIntTool::getClsGuid() const
    {
        return kClsId;
    }

    bool ConstantIntTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        (void)scope;
        const int value = propertyInt(kValueKey).value_or(0);
        auto* out_pin = getSourcePin(kOutKey);
        if(out_pin == nullptr){
            AGV_LOG_ERROR("Output pin:{} is missing, tool:{}", kOutKey, iid());
            return false;
        }
        out_pin->mutableDataBuffer().setIntValue(value);
        return true;
    }

}
