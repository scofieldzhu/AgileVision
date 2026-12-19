#include "agile_vision/core/engine.h"
#include "agile_vision/core/process.h"

#include <chrono>
#include <cstdio>

int main()
{
    agv::core::Process process("install-consumer");
    agv::core::Engine engine(1);
    const auto work_id = engine.commit(&process, agv::core::Engine::ResultCallback());
    if(work_id == agv::core::kNullId){
        std::fprintf(stderr, "consumer commit failed\n");
        return 1;
    }
    if(engine.wait(work_id, std::chrono::seconds(5)) != agv::core::Engine::WaitResult::kOk){
        std::fprintf(stderr, "consumer wait failed\n");
        return 2;
    }
    agv::core::WorkResult result;
    if(!engine.getResult(work_id, &result) || !result.success){
        std::fprintf(stderr, "consumer process failed\n");
        return 3;
    }
    std::printf("install consumer passed\n");
    return 0;
}
