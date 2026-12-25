/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: sync_procedure_tool.cpp
 *   Copyright (c) 2026 scofieldzhu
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
#include "sync_procedure_tool.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/process_run_control.h"

namespace agv::toolbox::sync_procedure {

    using namespace agv::core;

    SyncProcedureTool::SyncProcedureTool(const std::string& iid)
        : Tool(iid)
    {
        declareProperty(kProcessIID, DataSpec::SingleString(), "Child process iid");
    }

    SyncProcedureTool::~SyncProcedureTool()
    {
    }

    std::string SyncProcedureTool::getClsGuid() const
    {
        return kClsId;
    }

    bool SyncProcedureTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        auto* host = hostProcess();
        const auto iid = propertyString(kProcessIID).value_or(String());
        auto* child = (host == nullptr || iid.empty()) ? nullptr : host->findChild(iid, false);
        if(child == nullptr){
            AGV_LOG_ERROR("Sync procedure tool:{} cannot find direct child process:{}", nameCopy(), iid);
            return false;
        }
        if(scope.engine == nullptr){
            AGV_LOG_ERROR("Sync procedure tool:{} requires an execution engine", nameCopy());
            return false;
        }
        if(!process_run_control::RunChildInline(child, scope)){
            AGV_LOG_ERROR("Sync procedure tool:{} failed inline child:{}", nameCopy(), iid);
            return false;
        }
        return true;
    }

    SyncProcedureToolInterface* AsSyncProcedureToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<SyncProcedureToolInterface*>(tool);
    }

}
