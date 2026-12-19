/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: test_solution.cpp  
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

#include "test_solution.h"
#include "agile_vision/core/engine.h"
#include "agile_vision/core/process.h"
#include "agile_vision/core/tool.h"
#include "agile_vision/basic/str_util.h"
#include "agile_vision/basic/dbg_tracker.h"
#include "agile_vision/core/tool_factory.h"
#include "agile_vision/basic/log_service.h"
#include <chrono>
using namespace agv;
using namespace agv::core;
using namespace std::filesystem;

namespace {
    ToolFactory stToolFactory;
    std::string stLocalImage2dClsId = "dbd43f17-8e6d-4776-b383-a73b75b20601";
    const PinKey kImagePath{"ImagePath"};
    const PinKey kDirType{"DirType"};
    const PinKey kImageData{"ImageData"};
    path stExecDir;

    path ExecutableDirectory()
    {
#ifdef PLATFORM_WIN
        char exe_path[MAX_PATH] = {0};
        if(GetModuleFileNameA(nullptr, exe_path, MAX_PATH) == 0){
            return current_path();
        }
        return path(exe_path).parent_path();
#elif defined(PLATFORM_LINUX)
        std::error_code ec;
        const auto exe_path = read_symlink("/proc/self/exe", ec);
        return ec ? current_path() : exe_path.parent_path();
#else
        return current_path();
#endif
    }
}

void InitToolFactory()
{
    _AUTO_FUNC_TRACK_
    path tool_root_dir = stExecDir;
    for(const auto& it : directory_iterator(tool_root_dir)){
        auto cur_path = it.path();
        if(is_regular_file(cur_path) && cur_path.extension() == ".agvt"){
            auto load_status = stToolFactory.loadToolFile(cur_path);
            AGV_LOG_TRACE("Load tool:[{}] {}!", cur_path.filename().string(), load_status ? "Successfully" : "Failed");
        }
    }
}

void InitProcess(ProcessPtr p)
{
    _AUTO_FUNC_TRACK_
    path img_path = stExecDir;
    img_path /= "ImageCalib.bmp";
    ToolUPtr local_image = stToolFactory.createTool(stLocalImage2dClsId, NewUid());
    if(local_image == nullptr){
        AGV_LOG_WARN("LocalImage2d tool is unavailable, demo step skipped");
        return;
    }
    // 属性由工具自身声明；外部插件尚未迁移到属性 API 时这里返回 false，只记录不阻断演示。
    const bool path_ok = local_image->setPropertyString(kImagePath, img_path.string());
    const bool dir_ok = local_image->setPropertyInt(kDirType, 0);
    if(!path_ok || !dir_ok){
        AGV_LOG_WARN("LocalImage2d doesn't declare ImagePath/DirType properties yet");
    }
    p->appendTool(std::move(local_image));
}

void Test_Solution()
{
    _AUTO_FUNC_TRACK_
    stExecDir = ExecutableDirectory();
    InitToolFactory();
    Process root(NewUid());
    InitProcess(&root);
    Engine engine(3);
    const auto work_id = engine.commit(&root, Engine::ResultCallback());
    if(work_id != kNullId){
        engine.wait(work_id, std::chrono::seconds(30));
    }
}
