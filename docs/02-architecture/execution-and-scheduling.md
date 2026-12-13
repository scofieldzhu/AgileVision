# 执行引擎与调度

## 4.1 运行主链路

```
Solution::run()
  └─ 对每个根 Process：
       ├─ validateExecutionPlanRecursive()：有环则跳过、不提交
       ├─ engine.commit(process, finish_cb, nullptr, mode) → 创建 ExecutionScope、记 lastWorkId
       └─ Solution 记录 work_ids_[process iid]
                 └─ Engine::commit：
                      ├─ work_id_seed_.next() 分配 wkid
                      ├─ 构造 Work{process, callbacks, scope, promise<WorkResult>, future<WorkResult>}
                      ├─ 创建 ExecutionScope{engine, root_work_id, abort}，parent 非空时挂父令牌
                      ├─ 插入 running_work_table_，记录 process->lastWorkId
                      └─ 投递 RunThreadTask 到 ThreadPool
                           ├─ process->run(*work->scope) → success
                           ├─ 组装 WorkResult{work_id, success, cancelled, error, elapsed}
                           ├─ prm.set_value(result) → result_callback(result)
                           ├─ 登记 completed_results_[wkid]
                           └─ 从 running_work_table_ 移除该 Work
```

## 4.2 Engine 接口

定义于 `core/engine.h/.cpp`。

| 接口 | 说明 |
| --- | --- |
| `WkId commit(p, cb, parent = nullptr, mode = kTopological)` | 异步提交：分配工作 ID、创建 **ExecutionScope**、按 `ProcessRunMode` 投递线程池任务并记录 `p->lastWorkId()`；`parent` 非空时继承父令牌与截止时间（父取消/超时→子级联） |
| `WkId commit(p, FinishCallback cb, parent, mode)` | 旧签名兼容重载，内部适配为结果回调后仅回传 wkid |
| `bool runBatch(const TaskBatch& tasks)` | 提交一批任务并阻塞至全部完成；在池线程内调用会退化为顺序执行，避免同池等待造成线程饥饿 |
| `wkid_t get(ProcessPtr p) const` | 查询某过程当前的工作 ID，未找到返回 `kNullId` |
| `bool exist(wkid_t w) const` | 判断工作是否仍在运行表中 |
| `void cancel(WkId w, bool wait_infinite)` | 协作式取消：取消 Work 的共享 `AbortToken` 并标记 `cancelled`；若在目标工作自己的工作线程内调用，会跳过阻塞等待（自等必然死锁） |
| `WaitResult wait(wkid_t w, chrono::milliseconds timeout)` | 等待工作完成，返回 `kOk / kTimeout / kNotFound / kUnk` |
| `bool getResult(wkid_t w, WorkResult* out) const` | 查询已完成工作的结果；不消费结果 |
| `using FinishCallback = std::function<void(wkid_t)>` | 旧完成回调签名，保留兼容 |
| `using ResultCallback = std::function<void(const WorkResult&)>` | 结果回调签名，承载成功/失败与耗时 |

关键成员：`ThreadPool thread_pool_`、`map<wkid_t, WorkSPtr> running_work_table_`、`map<wkid_t, WorkResult> completed_results_`（上限 4096 条，超出淘汰最早记录）+ 同一把互斥量、`IdSeed<wkid_t> work_id_seed_{0}`。`friend struct RunThreadTask` 允许任务访问私有表。

### 4.2.1 WorkResult 结果契约

`WorkResult{work_id, success, cancelled, error, elapsed}` 由 `promise<WorkResult>`、`ResultCallback` 与 `getResult()` 三条路径共同承载：

- `success` 取自 `Process::run()` 的返回值；派发异常时为 false；协作取消导致的提前跳出仍按 Process 自身返回值判定（当前为 true）。
- `cancelled` 由 `Engine::cancel()` 写入 Work 的原子标志，任务结束时读取。
- `error` 记录异常文本，无异常时为空。
- `elapsed` 基于 `steady_clock` 统计执行耗时（毫秒）。

`WaitResult::kNotFound` 专门用于区分“从未提交”与“已完成但工作表已清理”：后者可从 `completed_results_` 查到并仍返回 `kOk`。`FinishCallback` 重载保留兼容，没有结果回调时才触发。回调异常会被捕获记录，不影响结果登记与工作表清理。

## 4.3 工作 ID 与生命周期

- `wkid_t = uint32_t`，空值 `kNullId = 0`，由 `IdSeed<wkid_t>`（basic 模块的 header-only 无符号整型 ID 生成器）顺序分配，达到最大值时回绕到初始值。
- `Work` 内持 `std::promise<WorkResult>` 与 `std::future<WorkResult>`，供 `wait()` 阻塞等待完成信号。
- `exist()` 通过查询 `running_work_table_` 判断工作是否仍在运行。
- `commit()` 记录 `process->lastWorkId()`（供 `ProcessRunner::wait` 与工具取消自身工作）；`RunThreadTask` 只记录执行线程 id（`Work::runner_id`），供 `cancel()` 识别自等。
- 工作完成后 `RunThreadTask` 先置 promise 值、再触发回调（避免回调内 `wait()` 等自身），最后持锁登记结果并从运行表移除。
- `commit()` 在入队失败（池已停止）时会回滚工作表并返回 `kNullId`，避免调用方永远等不到结果。

## 4.4 协作式取消

`Engine::cancel(w, wait_infinite)` 不强制终止线程，而是取消目标 `Work` 所属 `ExecutionScope` 的共享 `AbortToken`，同时把 `cancelled` 原子标志置位，使完成回调可区分“正常结束”与“被取消”。`Process::run()` 在每个 Tool 执行间隙、并行入口在每层开始前检查 scope 的取消/超时状态，命中则跳出循环。这是一种安全的协作式取消，避免跨线程强杀带来的资源不一致。

早期实现另有 `Process::interrupt_`（`std::atomic_bool`）与 `setInterrupt()` 逐过程中断标志；由于第 24/28 组把取消统一收敛到 `ExecutionScope`，该标志只与 scope 检查重复，已删除。取消状态只有一个真相源：Work 的 `AbortToken`。

**自等检测**：`cancel(w, true)` 在目标工作自己的工作线程里调用时，等待自己的 future 会永久阻塞。`Work::runner_id` 记录了执行线程 id，`cancel()` 命中时只置标志、跳过阻塞等待并记一条告警——工具在自己的 `requestOutputData(scope)` 里取消自身所属工作不再死锁。

**取消的传播**：父子过程与工具看到的是同一个 `AbortToken`，因此父级取消会被子过程（含同步拉起的子过程）立即感知；不再有 `Process::setInterrupt` 这类逐过程标志。

**异步子过程的级联**：在某个执行作用域内 `commit` 出去的异步子工作，会把新工作的令牌挂到父令牌上（`AbortToken::setParent`）。父级取消沿链向下生效，子级取消**不影响**父级；`WorkResult::cancelled` 同时反映直接取消与级联取消。链只在工作创建阶段建立，运行期只读。

## 4.5 执行模式：统一异步

core 不提供任何同步执行入口：`Engine`、`Process`、`Solution` 的执行一律通过 `Engine::commit` 投递到线程池，由引擎工作线程调用 `Process::execute(scope, mode)`。

| 层次 | 异步入口 | 说明 |
| --- | --- | --- |
| `Solution` | `run()` / `run(RunOptions)` | 对每个根过程先 `validateExecutionPlanRecursive()` 判环，再 `Engine::commit`；`kLoop` 由循环线程逐轮 commit + 等待 |
| `Engine` | `commit(p, cb, parent, mode)` | 返回 `WkId`；`mode` 选择执行策略（见 4.5.1）；`wait/cancel/getResult` 用于等待与取消 |
| `Process` | 无公共执行入口 | `execute(scope, mode)` 私有，仅 `Engine`（工作线程）与 `ProcessRunner`（内联子过程）可调用 |

**同步语义由调用方自行实现**：需要"提交后等结果"的调用方用 `commit` + `wait`（+`getResult`）自行组装；`ProcessRunner::runChildInline()` 是框架内部的子过程内联执行器，仅供控制流工具使用，不属于公共同步接口。

### 4.5.1 Process 的执行策略（由 Engine::commit 指定）

| `ProcessRunMode` | 语义 |
| --- | --- |
| `kTopological`（默认） | 编译（或复用）执行计划后按稳定拓扑序串行执行；有环拒绝执行 |
| `kConfiguredOrder` | 旧语义逃生口：严格按配置顺序执行，不建图、不判环 |
| `kParallelLayers` | 同层工具并行、层间屏障等待；分层复用同一份执行计划 |

三者共享"失败不短路 + 原子中断复位"的结果语义；并行策略额外隔离工具异常并保证层间 happens-before。

**执行作用域（ExecutionScope）**：见 §4.9；默认入口与逃生口都会在进入工具循环前检查 scope 的取消与截止时间。

**执行计划（ExecutionPlan）**：`Process` 内部缓存 `plan_levels_`，由**稳定 Kahn** 生成——初始层与每层都按工具在配置中的下标升序出队，因此：

- 有数据依赖的工具严格按拓扑序执行（建序反了会被自动修正）；
- 互不依赖的工具仍保持配置顺序（初始化、日志类工具不会被重排）。

计划在 `appendTool/insertTool/removeTool`、`connect`、拓扑帧加载后置 dirty；`ensureExecutionPlan()` 可显式编译，`invalidateExecutionPlan()` 可显式失效。有环时编译失败、本次工作失败且**一个工具都不执行**。需要旧"按配置顺序、不判环"语义的调用方改用 `ProcessRunMode::kConfiguredOrder`。

代价：`kTopological` 首次执行会建一次图（O(V+E)），之后复用缓存；运行期不允许改拓扑（改动只会置 dirty，当前帧仍按已取出的计划执行）。

并行策略的执行后端：`scope.engine` 非空时经 `Engine::runBatch` 在线程池上执行（受 `Engine` 的并发上限约束）；为空时退化为 `std::async`。若调用本身发生在池线程内，`runBatch` 改为顺序执行，避免与线程数耦合导致的饥饿。

运行期状态不再存在共享的 `RunContext` 里：引擎、工作号、取消令牌、截止时间与循环控制都只在当次 `ExecutionScope` 中。

`Solution` 提供批量聚合接口：`run()` / `run(const RunOptions&)`（均异步提交）、`waitAll(timeout)`（超时上限对整批生效）、`cancelAll(wait_infinite)`、`getWorkResult(process_iid, out)`。这样外部可以等待、取消并读取每个根过程的执行结果，而不必直接访问 Engine 私有工作表。`Solution::run()` 的异步回调按值捕获过程别名，避免根过程先于回调析构时的悬垂引用。

### 4.5.2 Solution 运行模式

`core/solution.h` 用 `RunOptions` 描述运行模式，支持**单次执行**与**循环执行**：

| 字段 | 说明 |
| --- | --- |
| `mode` | `RunMode::kSingle`：每个根过程各执行一次；`RunMode::kLoop`：根过程反复执行直到 `stop()` 或达到 `max_cycles` |
| `max_cycles` | 仅 `kLoop`：循环轮数上限，0 表示无限循环 |
| `interval` | 仅 `kLoop`：每轮结束后的间隔 |
| `stop_on_failure` | 仅 `kLoop`：单轮失败是否停止；默认 false，记录警告后继续下一轮 |

语义：

- **单次**：与原 `run(bool)` 完全一致；`waitAll / cancelAll / getWorkResult` 按工作号工作。
- **循环**：为每个根过程启动一个后台循环线程并立即返回。每轮先 `validateExecutionPlanRecursive()` 判环，再以**独立的 AbortToken**（父令牌为循环令牌）同步执行——`stop()` 只中断当前轮，不会把已取消状态带进下一轮。
- `stop()`：置停止标志、取消循环令牌并 join 全部循环线程；`isRunning()` 表示是否仍有循环线程在跑（达到 `max_cycles` 后自然变为 false）。
- `waitAll(timeout)`：循环模式下等待循环结束（自然结束或被 stop），超时返回 false。
- `cancelAll()`：先 `stop()` 再取消单次模式提交的工作。
- 循环期间不要增删根过程或改拓扑；结构变更应在运行前完成。

## 4.6 线程池

`basic/thread_pool.h/.cpp` 的 `agv::ThreadPool` 是固定 worker 数的任务队列：

- 构造 `explicit ThreadPool(size_t number)` 启动 number 个 worker。
- `tryEnqueue(task_func&&)` 把 `std::function<void()>` 入队并 `cv_.notify_one()`；池正在停止时返回 false，供调用方回滚。
- `enqueue()` 是忽略返回值的兼容封装。
- `isWorkerThread()` 用 `thread_local` 标记判断当前线程是否属于本池，供 `Engine::runBatch` 规避同池等待。
- worker 循环 `cv_.wait`，条件为“停止 或 有任务”，取队首执行。
- 析构置 `stop_ = true`、`notify_all()` 并 `join()` 全部线程。

## 4.6.1 子过程执行入口 ProcessRunner

`core/process_runner.h/.cpp` 提供子过程执行的统一封装，避免各编排工具重复拼接 engine 调用：

| 接口 | 说明 |
| --- | --- |
| `runChildInline(child, scope)` | 框架内部用：在当前线程内联执行子过程（继承取消令牌/截止时间，不占 worker） |
| `runAsync(child, scope)` | 异步提交子过程，令牌挂到父令牌上，返回 work_id |
| `wait(child, scope, timeout)` | 按 `engine->get(child)` 或 `child->lastWorkId()` 等待；从未提交返回 kNotFound |
| `findChild(host, iid)` | 沿宿主根进程递归按 iid 查找子过程 |

引擎与取消令牌全部来自调用方传入的 `ExecutionScope`，不再从过程上下文猜测。

## 4.7 工具执行的状态机

每个 `Tool::run()` 内部：

1. Status Pin 置 0（成功）。
2. 作用域检查：`scope.isCancelled() || scope.isExpired()` 时置 Status=2 并跳过执行。
3. `checkPinDataCompatible()`：遍历 Pin 字典，跳过非 Input 与 optional Pin；必选 SinkPin 必须已绑定 source，且 `DataSpec::compatibleWith()` 校验通过。失败则 Status=1 并返回 false。
4. `requestOutputData(scope)`：派生类实现具体算法，经 SinkPin 读取上游数据、写 SourcePin；`scope` 显式携带引擎、取消令牌与截止时间。失败则 Status=3 并返回 false。
5. 返回 true。

引擎工作线程调用 `Process::execute()`，后者按序调用每个 `Tool::run()`，并以显式循环聚合结果：即使某个工具失败，其后的工具仍会继续执行，最终返回 false；失败工具不会被短路跳过。这一语义由冒烟用例 `Process runs all tools even if an earlier one fails` 守护。已执行的工具不会被回滚。

## 4.8 并发要点

- `Process::run_mutex_` 保证同一 Process 不会被并发执行。
- `Engine::running_work_table_mutex_` 保护工作表的增删查。
- `IdSeed` 非线程安全，仅在 Engine 内部顺序分配 ID。
- `Timestamp`（basic）基于 `std::atomic_uint64_t`，用于跨线程时间戳/序号。
- 跨线程 ID/工作号统一使用 `WkId` 与原子计数，符合编码规范 §13。
- 同一线程池内不要"提交后阻塞等待同池任务"：`runBatch` 会退化为顺序执行，`cancel(wait=true)` 只在等待自身时被拦截。

## 4.9 执行作用域（ExecutionScope）

`core/execution_scope.h` 定义了一次执行的上下文，用来替代"每个对象各持一份、逐层就地写"的 `RunContext`：

```cpp
class AbortToken { void cancel(); bool cancelled()const; };  // 父子/工具共享

struct ExecutionScope
{
    Engine* engine = nullptr;          // 本次执行使用的引擎
    WkId root_work_id = kNullId;       // 根工作号
    std::shared_ptr<AbortToken> abort; // 取消令牌
    bool has_deadline = false;         // 可选截止时间
    std::chrono::steady_clock::time_point deadline{};
    bool isExpired()const;
    bool isCancelled()const;
};
```

**生命周期与传播**：

- `Engine::commit` 为每个工作创建 scope 并存入 `Work`；`RunThreadTask` 调 `Process::execute(work->scope, work->mode)`。
- scope 全程显式传参：`Process::execute(scope, mode)` → `Tool::run(scope)` → `requestOutputData(scope)`，没有 thread-local 绑定，也没有隐式查找。
- 控制流工具需要"跑完子过程再继续"时用 `ProcessRunner::runChildInline(child, scope)`：在当前线程内联执行，直接复用父 scope，不占用额外 worker。
- 异步提交的子过程是**独立工作**，拥有自己的 scope 与令牌；调用 `commit(..., &parent_scope)` 时令牌与截止时间从父 scope 继承：父级取消/超时会级联到它，子级取消不影响父级。
- `Process` / `Solution` 没有无参或同步执行入口；`Tool::run()` 仍保留为工具单次执行（插件预览/测试），不属于过程级执行入口。
- `Solution::run()` 的判环已并入计划：`Process::validateExecutionPlanRecursive()` 递归编译各过程计划并缓存，不再临时构造 `RelationshipNetwork`；`Process::checkDataflowCycle()` 保留为只读诊断接口（内部仍用临时图）。

**与 RunContext 的关系**：`RunContext` 已删除，core 只保留异步执行（`Engine::commit`）；需要同步语义的调用方自行 `commit + wait`。工作号由 `Engine` 返回、`Solution` 记录，过程侧用 `lastWorkId()` 保留最近一次异步提交；`is_running` 由 `run_mutex_` 与 scope 生命周期取代。
