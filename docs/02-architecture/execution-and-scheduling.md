# 执行引擎与调度

## 4.1 运行主链路

```
Engine::commit / startLoop（使用方独立持有 Engine）
  ├─ 单次：commit(process, cb, parent, mode) → 工作线程 execute(scope, mode)
  └─ 循环：startLoop(process, LoopOptions) → 循环线程逐轮 commit + 等待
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
| `WorkHandle commitWithResult(p, parent, mode)` | 提交并返回结果句柄（`work_id` + `std::shared_future<WorkResult>`）；结果随句柄生命周期保留，不受结果表淘汰影响 |
| `bool runBatch(const TaskBatch& tasks)` | 提交一批任务并阻塞至全部完成；在池线程内调用会退化为顺序执行（预期路径）；返回 false 仅表示线程池正在停止、任务改为调用线程就地执行 |
| `wkid_t get(ProcessPtr p) const` | 查询某过程当前的工作 ID，未找到返回 `kNullId` |
| `bool exist(wkid_t w) const` | 判断工作是否仍在运行表中 |
| `void cancel(WkId w, bool wait_infinite)` | 协作式取消：取消 Work 的共享 `AbortToken` 并标记 `cancelled`；若在目标工作自己的工作线程内调用，会跳过阻塞等待（自等必然死锁） |
| `WaitResult wait(wkid_t w, chrono::milliseconds timeout)` | 等待工作完成，返回 `kOk / kTimeout / kNotFound / kUnk` |
| `bool getResult(wkid_t w, WorkResult* out) const` | 查询已完成工作的结果；不消费结果 |
| `using FinishCallback = std::function<void(wkid_t)>` | 旧完成回调签名，保留兼容 |
| `using ResultCallback = std::function<void(const WorkResult&)>` | 结果回调签名，承载成功/失败与耗时 |

关键成员：`ThreadPool thread_pool_`、`map<wkid_t, WorkSPtr> running_work_table_`、`map<wkid_t, WorkResult> completed_results_`（容量由构造参数控制，默认 4096 条，超出淘汰最早记录并记录告警）+ 同一把互斥量、`IdSeed<wkid_t> work_id_seed_{0}`。`friend struct RunThreadTask` 允许任务访问私有表。需要长期保留结果时使用 `commitWithResult` 的句柄，不依赖结果表。

### 4.2.1 WorkResult 结果契约

`WorkResult{work_id, success, cancelled, error, elapsed}` 由 `promise<WorkResult>`、`ResultCallback` 与 `getResult()` 三条路径共同承载：

- `success` 取自 `Process::execute()` 的返回值；派发异常时为 false；协作取消导致的提前跳出仍按 Process 自身返回值判定（当前为 true）。
- `cancelled` 由 `Engine::cancel()` 写入 Work 的原子标志，任务结束时读取。
- `error` 记录异常文本，无异常时为空。
- `elapsed` 基于 `steady_clock` 统计执行耗时（毫秒）。

`WaitResult::kNotFound` 用于“从未提交”或“结果已被结果表淘汰”（可结合 `commitWithResult` 句柄避免后者）；已完成且仍在结果表中的工作返回 `kOk`。`FinishCallback` 重载保留兼容，没有结果回调时才触发。回调异常会被捕获记录，不影响结果登记与工作表清理。

## 4.3 工作 ID 与生命周期

- `wkid_t = uint32_t`，空值 `kNullId = 0`，由 `IdSeed<wkid_t>`（basic 模块的 header-only 无符号整型 ID 生成器）顺序分配，达到最大值时回绕到初始值。
- `Work` 内持 `std::promise<WorkResult>` 与 `std::shared_future<WorkResult>`（提交后可复制给 `WorkHandle`），供 `wait()` 阻塞等待完成信号。
- `exist()` 通过查询 `running_work_table_` 判断工作是否仍在运行。
- `commit()` 记录 `process->lastWorkId()`（供 `process_run_control::Wait` 与工具取消自身工作）；`RunThreadTask` 只记录执行线程 id（`Work::runner_id`），供 `cancel()` 识别自等。
- 工作完成后 `RunThreadTask` 先在锁内登记结果并从运行表移除，再置 promise 值、最后触发回调；`wait()` 返回后 `getResult()` 必定可查，回调内再 `wait()` 自身也不会死锁（结果表可查到已完成工作）。
- `commit()` 在入队失败（池已停止）时会回滚工作表与该过程的 `lastWorkId` 并返回 `kNullId`，避免调用方永远等不到结果或误用失败的工作号。
- 构造参数：`max_thread_number == 0` 按 1 个工作线程处理（Engine 与 ThreadPool 均记录错误并钳制）；`max_completed_results == 0` 回落到默认 4096。
- 工作完成后除登记结果外，Engine 还会在 Process 上记录最近完成的工作号/引擎；即使结果表淘汰了该工作，`process_run_control::Wait` 也能区分“已完成”并返回 `kOk`。通用 `Engine::wait` 对已淘汰结果仍按文档返回 `kNotFound`（固定回归语义；`getResult` 已查不到，但 `commitWithResult` 的 `WorkHandle` 仍返回原结果），需要长期结果请用 `commitWithResult`。

## 4.4 协作式取消

`Engine::cancel(w, wait_infinite)` 不强制终止线程，而是取消目标 `Work` 所属 `ExecutionScope` 的共享 `AbortToken`，同时把 `cancelled` 原子标志置位，使完成回调可区分“正常结束”与“被取消”。`Process::execute()` 在每个 Tool 执行间隙、并行入口在每层开始前检查 scope 的取消/超时状态，命中则跳出循环。这是一种安全的协作式取消，避免跨线程强杀带来的资源不一致。

早期实现另有 `Process::interrupt_`（`std::atomic_bool`）与 `setInterrupt()` 逐过程中断标志；由于第 24/28 组把取消统一收敛到 `ExecutionScope`，该标志只与 scope 检查重复，已删除。取消状态只有一个真相源：Work 的 `AbortToken`。

**自等检测**：`cancel(w, true)` 在目标工作自己的工作线程里调用时，等待自己的 future 会永久阻塞。`Work::runner_id` 记录了执行线程 id，`cancel()` 命中时只置标志、跳过阻塞等待并记一条告警——工具在自己的 `requestOutputData(scope)` 里取消自身所属工作不再死锁。

**取消的传播**：父子过程与工具看到的是同一个 `AbortToken`，因此父级取消会被子过程（含同步拉起的子过程）立即感知；不再有 `Process::setInterrupt` 这类逐过程标志。

**异步子过程的级联**：在某个执行作用域内 `commit` 出去的异步子工作，会把新工作的令牌挂到父令牌上（`AbortToken::setParent`）。父级取消沿链向下生效，子级取消**不影响**父级；`WorkResult::cancelled` 同时反映直接取消与级联取消。链只在工作创建阶段建立，运行期只读。

## 4.5 执行模式：统一异步

core 不提供任何同步执行入口：执行一律通过 `Engine::commit` 投递到线程池，由引擎工作线程调用 `Process::execute(scope, mode)`；循环由 `Engine::startLoop` 编排。**任何 Process 执行（含内联子过程）都要求 `scope.engine` 非空**，缺引擎直接失败；同一过程同一时刻只能由一个 Engine 执行：`Engine::commit` 在提交阶段对过程做过程级预占（`reserved_engine_/reserved_work_id_`），另一个引擎在目标尚未真正开始执行前就会被拒绝；`Process::execute` 消费匹配的预占并再次校验活动引擎；只有纯 `Tool::run` 预览/测试可以不带引擎。

| 层次 | 异步入口 | 说明 |
| --- | --- | --- |
| `Engine` | `commit(p, cb, parent, mode)` | 单次执行，返回 `WkId`；`mode` 选择执行策略（见 4.5.1）；`wait/cancel/getResult` 用于等待与取消 |
| `Engine` | `startLoop / stopLoop / isLooping / waitLoop` | 循环执行（见 4.5.2），每轮内部 commit + 等待 |
| `Process` | 无公共执行入口 | `execute(scope, mode)` 私有，仅 `Engine`（工作线程）与 `process_run_control`（内联子过程）可调用 |

**同步语义由调用方自行实现**：需要"提交后等结果"的调用方用 `commit` + `wait`（+`getResult`）自行组装；`process_run_control::RunChildInline()` 是框架内部的子过程内联执行器，仅供控制流工具使用，不属于公共同步接口。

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

计划在 `appendTool/insertTool/removeTool`、`connect`、拓扑帧加载后由 `Tool`/`TopologyCodec` 置 dirty（`invalidateExecutionPlan` 为私有），Engine 工作线程在执行前编译/复用计划。有环时编译失败、本次工作失败且**一个工具都不执行**。需要旧"按配置顺序、不判环"语义的调用方改用 `ProcessRunMode::kConfiguredOrder`。

代价：`kTopological` 首次执行会建一次图（O(V+E)），之后复用缓存；运行期不允许改拓扑（改动只会置 dirty，当前帧仍按已取出的计划执行）。

并行策略的执行后端：统一经 `Engine::runBatch` 在线程池上执行（受 `Engine` 的并发上限约束），不再有 `std::async` 回退。若调用本身发生在池线程内，`runBatch` 改为顺序执行，避免同池等待造成饥饿；引擎停止导致任务就地执行时 `runBatch` 返回 false 并记录告警，该层工具的执行结果仍按每个任务自身的成功/失败聚合。

运行期状态不再存在共享的 `RunContext` 里：引擎、工作号、取消令牌、截止时间与循环控制都只在当次 `ExecutionScope` 中。

Engine 按工作号提供 `wait / cancel / getResult`；需要批量等待或取消的调用方自行收集 `WkId` 后逐个处理（core 不再提供容器级聚合接口）。工作/循环只保存裸 `Process*`，Engine 不拥有 Process；调用方必须在工作或循环结束前保持 Process 存活（含其子树），否则异步任务会访问悬垂指针。

### 4.5.2 Engine 循环执行（startLoop）

单次执行 = `commit`；循环执行由 Engine 提供：

| 接口 | 说明 |
| --- | --- |
| `startLoop(p, LoopOptions)` | 后台循环线程：每轮先 `validateExecutionPlanRecursive()`，再 `commit` 并等待本轮完成；立即返回 |
| `stopLoop(p)` | 取消循环令牌并唤醒间隔等待；当前轮通过父令牌级联取消。从循环线程自身调用时 detach；从本 Engine 工作线程/结果回调调用时只取消并延迟 join（避免与“等待本轮完成”互等），由后续 stopLoop/startLoop/析构回收 |
| `isLooping(p)` | 是否仍有循环在跑（达到 `max_cycles` 后自然变 false） |
| `waitLoop(p, timeout)` | 等待循环结束，超时返回 false |

`LoopOptions`：

| 字段 | 说明 |
| --- | --- |
| `max_cycles` | 轮数上限，0 表示无限循环 |
| `interval` | 每轮结束后的间隔 |
| `stop_on_failure` | 单轮失败是否停止；默认 false，记录警告后继续下一轮 |

- 循环线程不是线程池 worker，因此可以安全地"提交一轮 + 阻塞等待"，不占用池线程。间隔等待使用 condition_variable，可被 stopLoop/析构立即唤醒，不因长 interval 阻塞停止。
- `interval = 0` 的**成功**循环仍保持连续执行；当某一轮失败且 `stop_on_failure = false` 时，在下一轮前自动退避 10ms（不新增 LoopOptions 字段，零间隔的失败循环不会空转重试），该退避同样可被 stopLoop 立即唤醒。
- 循环期间不要增删子过程或改拓扑；结构变更应在运行前完成。
- 在自身工作线程/结果回调中调用 stopLoop 会延迟回收循环线程；不要在工具内销毁 Engine 或依赖 stopLoop 已完成 join。

## 4.6 线程池

`basic/thread_pool.h/.cpp` 的 `agv::ThreadPool` 是固定 worker 数的任务队列：

- 构造 `explicit ThreadPool(size_t number)` 启动 number 个 worker。
- `tryEnqueue(task_func&&)` 把 `std::function<void()>` 入队并 `cv_.notify_one()`；池正在停止时返回 false，供调用方回滚。
- `enqueue()` 是忽略返回值的兼容封装。
- `isWorkerThread()` 用 `thread_local` 记录当前线程所属的池身份并比较，供 `Engine::runBatch` 规避同池等待（避免跨池误判）。
- worker 循环 `cv_.wait`，条件为“停止 或 有任务”，取队首执行。
- `shutdown()` 置 `stop_ = true`、`notify_all()`、`join()` 全部线程并清空未开始的队列；可重复调用，析构会自动调用。
- `Engine::~Engine()` 在回收循环线程后显式调用 `thread_pool_.shutdown()`，再对仍未开始的工作释放过程预占并把结果句柄以满足的状态置为 cancelled/failed，避免排队工作永不返回或过程残留无效引擎预占。

## 4.6.1 子过程运行控制 process_run_control

`core/process_run_control.h/.cpp` 只保留两个无法由公共接口直接表达的辅助能力（异步提交直接用 `Engine::commit`、按 iid 查找直接用 `Process::findChild`，不再包一层）：

| 接口 | 说明 |
| --- | --- |
| `process_run_control::RunChildInline(child, scope)` | 框架内部用：在当前线程内联执行子过程（要求 `scope.engine` 非空；继承取消令牌/截止时间，不占 worker） |
| `process_run_control::Wait(child, scope, timeout)` | 按 `engine->get(child)` 或过程记录的最近工作号等待；从未提交返回 kNotFound |

引擎与取消令牌全部来自调用方传入的 `ExecutionScope`，不再从过程上下文猜测。

## 4.7 工具执行的状态机

每个 `Tool::run()` 内部：

1. 作用域检查：`scope.isCancelled() || scope.isExpired()` 时写入 `ToolStatus::kScopeCancelledOrExpired` 并跳过执行。
2. `checkPinDataCompatible()`：遍历 Pin 字典，跳过非 Input 与 optional Pin；必选 SinkPin 必须已绑定 source，且 `DataSpec::compatibleWith()` 校验通过。通过前写入 `ToolStatus::kOk`，失败写 `kPinCheckFailed` 并返回 false。
3. `requestOutputData(scope)`：派生类实现具体算法，经 SinkPin 读取上游数据、写 SourcePin；`scope` 显式携带引擎、取消令牌与截止时间。失败写 `kRequestOutputDataFailed` 并返回 false。
5. 返回 true。

引擎工作线程调用 `Process::execute()`，后者按序调用每个 `Tool::run()`，并以显式循环聚合结果：即使某个工具失败，其后的工具仍会继续执行，最终返回 false；失败工具不会被短路跳过。这一语义由冒烟用例 `Process runs all tools even if an earlier one fails` 守护。已执行的工具不会被回滚。

## 4.8 并发要点

- `Process::run_mutex_` 保证同一 Process 不会被并发执行；`Process::structure_mutex_` 串行化工具/子过程的结构编辑。
- 同一 Process 同一时刻只能由一个 Engine 执行：`Engine::commit` 在目标尚未开始执行时也通过过程级预占拒绝其他引擎（预占使用过程树锁/结构锁，与执行入口登记同一锁序）；`Process::execute` 入口消费与 `scope.root_work_id` 匹配的预占并再次校验活动引擎；`lastWorkId`、最近完成工作按引擎唯一 `Engine::id()` 区分（单调唯一 id，不随对象析构后的地址复用而 ABA）。提交入队失败会回滚预占与最近工作号；Engine 析构会释放排队未执行工作的预占。
- 进程树结构由 `Process::treeMutex()`（递归锁）保护：`children_`/`parent_` 修改、整树序列化/重载、`getRoot`/`findChild` 统一加锁；严格单父，`appendChild` 拒绝自引用/祖先环/已有父过程以及正在执行的子树；`removeChild`/`clearChildren` 拒绝含执行中后代（`isExecutingInSubtree`）的子树；Process 析构时解除子过程父指针。
- 执行期间（`active_runs_ > 0`）拒绝 `appendTool/insertTool/removeTool`、`appendChild/removeChild/clearChildren`、`loadBytes` 以及 Tool 的配置写入（`setProperty*`/`resizeProperty`/`resetProperty`/`setName`/连接/校验与变更回调）；配置写入在宿主结构锁内重新检查执行状态，变更回调在释放锁后调用。执行结束后恢复可编辑。跨宿主 Process 的 Pin 连接直接拒绝。
- 公开迭代器 `begin()/end()`、裸指针返回值（`findTool/findChild/parent`）不提供跨线程生命周期保证；跨线程读取请用 `toolSnapshot()`、`child()` 等拷贝 API，并在结构编辑完成后使用。返回引用的 `alias()` / `Tool::name()` 已标记 `[[deprecated]]`，请改用 `aliasCopy()` / `nameCopy()`。
- `Engine::running_work_table_mutex_` 保护工作表的增删查；工作结果先登记再满足 promise，`wait()` 返回后 `getResult()` 必定可查。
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
- 控制流工具需要"跑完子过程再继续"时用 `process_run_control::RunChildInline(child, scope)`：在当前线程内联执行，直接复用父 scope，不占用额外 worker。
- 异步提交的子过程是**独立工作**，拥有自己的 scope 与令牌；调用 `commit(..., &parent_scope)` 时令牌与截止时间从父 scope 继承：父级取消/超时会级联到它，子级取消不影响父级。
- `Process` / `Solution` 没有无参或同步执行入口；`Tool::run()` 仍保留为工具单次执行（插件预览/测试），不属于过程级执行入口。
- 判环已并入计划：`Process::execute`（以及 Engine 循环入口的 `validateExecutionPlanRecursive`）递归编译各过程计划并缓存，不再临时构造 `RelationshipNetwork`；无调用的诊断接口已删除。

**与 RunContext 的关系**：`RunContext` 已删除，core 只保留异步执行（`Engine::commit` / `startLoop`）；需要同步语义的调用方自行 `commit + wait`。工作号由 `Engine` 返回并按 `WkId` 管理，过程侧用私有的 `lastWorkId()` 保留最近一次异步提交；`is_running` 由 `run_mutex_` 与 scope 生命周期取代。

## 4.10 线程模型与对象生命周期

- **锁顺序**：全局 `Process::treeMutex()` → 单个 Process 的 `structure_mutex_` → `run_mutex_`（执行路径）；已有代码只按该偏序加锁，不能反向持锁调用结构编辑。
- **结构锁范围**：工具增删、子过程增删、`loadBytes`、整树序列化、`Tool::connect`、Tool 配置写入均在结构锁内完成；执行登记（`active_runs_`）也在树锁/结构锁内，避免“检查未执行→执行启动”的竞态。`Process::execute` 内调用工具时不持结构锁（避免与工具回调互等），靠 `active_runs_` 阻止结构编辑。
- **Engine/Process 生命周期**：`Engine` 不持有 Process 的 `shared_ptr`；`Work` 与循环线程只保存裸指针。调用方必须在提交的工作完成、循环停止并回收之前保持根 Process 及全部子过程存活；不要在子树执行期间销毁其父过程或从树上移除（当前结构操作会检查 `isExecutingInSubtree` 并拒绝）。
- **Engine 线程**：工作线程、结果回调、循环线程都是 Engine 内部线程；结果回调在 `promise` 满足后于工作线程执行，回调异常会被捕获。`Engine` 析构会停止/回收循环、`shutdown()` 线程池、处理尚未开始的排队工作（结果 cancelled/failed，并释放过程预占），然后等待在途任务结束；丢弃的排队工作会在**析构线程**上满足 promise 并调用其 result/finish 回调（`shutting_down_` 使回调中的新 submit/startLoop 被拒绝）。仍然不要在 Engine 自己的工作线程或循环线程中销毁 Engine：析构入口会检测这两种自身线程并 `std::terminate()` fail-fast，不再进入未定义行为。
- **枚举与快照**：`Process::toolSnapshot()` 在结构锁内复制 Tool 指针，`Process::child()` 在树锁内复制子过程 `shared_ptr`，`aliasCopy()` 在结构锁内复制别名。裸指针/引用 API 仅适用于结构树静止时的单线程读取。
