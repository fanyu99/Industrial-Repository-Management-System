# WMS 每日实施计划

## 暂缓与后续增强项

- [ ] 普通任务的超时处理相关机制（暂缓，不阻塞当前纵向切片）。
- [ ] Day13 后续增强：增加产品关键词、分类、状态等筛选控件，并与 `ProductFilter`、`reloadCurrentPage()` 联动。
- [ ] 入库草稿订单编辑：Day21 只实现订单只读详情，草稿编辑及保存作为后续增强项。
- [ ] 大数据量产品选择：服务端产品联想搜索、远程分页加载与防抖暂缓；当前阶段先提供轻量的激活产品选项查询。
- [ ] 入库高级筛选面板：订单号、供应商、操作人、仓库等独立输入控件暂缓；Day21 先使用统一关键词搜索，并保留状态、仓库 ID 组合筛选。

## 当前进度摘要

### Day 1-Day 6：基础工程、数据库执行器与配置体系

- Day 1：项目结构、CMakePresets 和基础构建流程已完成。
- Day 2：`DatabaseTypes`、Qt 元类型、错误码和 `DatabaseExecutor` 状态机已完成。
- Day 3：`DatabaseWorker` 初始化、ODBC 配置、健康检查和连接关闭已完成，26 项测试已通过。
- Day 4：`DatabaseExecutor` 队列容量、`requestId`、队列满、无效任务和 `taskFinished` 映射已完成。
- Day 5：事务执行、`affectedRows` 守卫、事务结果状态、回滚与异步 shutdown 已完成。
- Day 6：`IniHelper`、`DatabaseConfigLoader`、`ConfigManager`、CMake 集成与配置单元测试已完成，构建和测试均已通过。

### Day 7-Day 9：数据库 Schema、安全认证与权限边界

- Day 7：版本化数据库 Schema、`001_initial.sql`、回滚脚本与验证 SQL 已完成。
- Day 8：`PasswordHasher`、PBKDF2 单元测试、算法边界修正与管理员 seed SQL 已完成，单元测试已通过。
- Day 9：认证领域模型、`SessionManager`、角色权限边界、`AuthService` 与 Fake Repository 测试已完成。

### Day 10-Day 13：物资主数据纵向切片

- Day 10：Product Entity、DTO、`IProductRepository`、`ProductService`、`FakeProductRepository` 与 ProductService 单元测试已完成；延迟回调场景已验证 owner 销毁后不会触发调用方 callback。
- Day 11：`MySqlProductRepository` 已完成，包含物资分页查询、按编码查询、创建、更新、启用/停用状态、数据库结果映射和 owner 生命周期守卫；debug 构建已通过。
- Day 12：`ProductTableModel`、Product 列表查询页面、分页数据展示、页面状态管理与 Presentation 层基础测试已完成，相关测试已通过。
- Day 13：Product 创建、编辑、启用/停用、刷新 UI，`ProductEditDialog`，分类/单位选项加载，行选择处理、增强版 `FakeProductRepository` 异步测试与真实 MySQL 链路验证已完成，相关测试已通过。
- Day 13 结论：物资主数据已经形成从 Presentation 到 Application 再到真实 MySQL Repository 的可运行、可测试、可演示纵向切片。
- Day 13 后续增强项未删除，已统一移动到本文“暂缓与后续增强项”。

### Day 14-Day 17：入库应用层、真实 Repository、确认事务与真实链路测试

- Day 14：入库单领域模型、创建请求 DTO、`IInboundRepository`、`InboundService`、`FakeInboundRepository` 与 InboundService 单元测试已完成；创建、确认、列表查询、权限、异常成功结果和 owner 生命周期场景已覆盖，测试通过。当前权限模型下创建权限拒绝测试跳过，不阻塞完成。
- Day 15：真实 `MySqlInboundRepository` 已建立，草稿创建、按 ID/订单号查询、分页查询和确认事务设计已经落地；Repository 层保持 SQL 与事务边界，Service 不直接拼接数据库事务。
- Day 16：`confirmOrder()` 已使用单事务串联订单状态守卫、库存余额 UPSERT、库存流水写入和审计日志写入；订单状态更新与审计写入均使用 `expectedAffectedRows` 作为事务守卫。真实链路已验证正常确认、多明细确认和重复确认三类场景均通过。审计日志失败回滚未单独保留非法 operatorId 用例，因为非法操作人会先被 `inbound_orders.operator_id` 外键约束拦截，当前记录为已知测试边界。
- Day 17：入库真实 MySQL 链路测试与异常注入已完成；已覆盖正常确认、多明细确认、重复确认不重复加库存、事务中途失败回滚、错误映射和关键表状态核对，测试通过。

### Day 18-Day 20：基础资料服务、页面联动与页面测试

- Day 18：单位与分类基础服务已完成并通过测试；已补齐 Product 页面依赖的基础数据服务能力，为后续页面联动提供稳定数据源。
- Day 19：`ProductPage` / `InboundPage` 页面联动、`PageNavigator` 分页组件、`InboundEditDialog` 基础数据异步加载与回显、checkbox 动态刷新、入库草稿创建页面链路均已完成；创建订单的真实 MySQL 链路和数据库结果已验证通过。
- Day 20：Presentation 自动化测试与真实 MySQL 页面链路验证已完成。`ProductTableModel`、`InboundTableModel`、`ProductEditDialog`、`InboundEditDialog` 共计 56 项测试通过，0 失败、0 跳过；真实订单列表映射、仓库加载、仓库加载失败时确认按钮保持禁用、Product/Inbound 页面真实数据加载均已验证。

## 当前滚动计划

> **更新时间：2026 年 9 月 13 日**
>
> **调整依据：** 按原计划第 6 周“审计查询 → 低库存预警 → CSV 导出 → 统计卡片”的顺序推进。当前仓库中库存查询相关源码已经存在，主程序也已接入库存与审计对象；用户已确认主程序全部文件已经构建。本次新增确认：`AuditLog` 相关 Application / Repository / Model / Dialog / Page 以及 UI 页面已经完成编写。
>
> **验收状态说明：** 本次只更新日程，不代替用户运行测试程序。因此，AuditLog 的“实现完成”和“构建接入完成”已记录，但对应测试程序运行结果、真实 MySQL 查询结果和手动 UI 验收仍标记为待确认；确认通过后再把 Day 27 标记为完整交付。

### Day 24-Day 26：库存查询与第 5 周收尾（实现已落地，验收待确认）

- `InventoryService`、`MySqlInventoryRepository`、`InventoryTableModel`、`InventoryPage` 已存在于源码中。
- 主程序已创建并注入 `MySqlInventoryRepository`、`InventoryService`，说明库存查询纵向切片已经接入应用启动链路。
- 本阶段不再重复安排库存功能开发；剩余工作只保留为对应测试程序、真实数据库链路和页面手动验收。
- 低库存预警仍未提前实现，按照原计划放到库存基础查询验收之后。

### Day 27：AuditLog 模块与 UI 实现（当前任务：实现完成，验证待确认）

**目标：** 完成审计日志只读查询纵向切片的收尾验证，确认它能够在现有登录、权限和主窗口架构中稳定运行。

**知识点：**

- 审计日志是不可修改的事实记录：页面只能查询和查看详情，不能提供编辑、删除或直接修改入口。
- `AuditLogService` 负责认证、`ViewAuditLogs` 权限检查、分页参数和时间范围校验；页面不直接访问 SQL 或 Repository。
- 审计列表 DTO 与详情展示职责分离；`AuditLogTableModel` 只负责把 DTO 映射为 Qt Model/View 数据。
- 时间范围筛选、操作人/目标关键字筛选、动作和目标类型筛选都应通过参数绑定传递到 Repository，不能拼接用户输入到 SQL。
- 异步查询要继续遵守 owner 生命周期保护和 latest-wins 规则，避免页面关闭或连续搜索后旧结果覆盖新结果。

**已完成的实施内容：**

- `AuditLogService`、`IAuditLogRepository`、`MySqlAuditLogRepository` 和审计 DTO 已完成。
- `AuditLogTableModel`、`AuditLogDetailDialog`、`AuditLogPage` 及其 `.ui` 页面已完成。
- AuditLog 相关 CMake 目标已经加入，主程序已创建并注入 `MySqlAuditLogRepository` 与 `AuditLogService`。
- 页面已具备关键字、操作人、动作、目标类型、时间范围筛选、分页、刷新、清除条件和详情查看入口。

**测试任务（直接运行已构建的测试程序，不重新构建）：**

- 运行现有与审计链路相关的测试程序，重点检查权限边界、审计写入/错误映射、Model 映射和页面状态。
- 真实 MySQL 手动验证：确认入库或出库后能查询到对应审计记录，操作人、动作、目标类型、来源单据和创建时间映射正确。
- UI 验证：无 `ViewAuditLogs` 权限时页面入口不可用或不可见；有权限时首次加载、搜索、清除、分页、刷新、查看详情均可用。
- 边界验证：起始时间晚于结束时间、空结果、数据库异常、页面关闭后异步结果返回、连续搜索旧结果晚返回。

**验收标准：**

- AuditLog 只读查询能够从主窗口进入，并通过 Service → Repository → MySQL 完成数据读取。
- 普通用户不能编辑或删除审计日志；权限拒绝结果与数据库异常、空结果能够区分。
- 列表和详情字段显示正确，筛选、分页、刷新和页面生命周期行为稳定。
- 对应测试程序与真实 MySQL/UI 验证通过后，才将本日标记为“已完成”。

### Day 28：低库存预警应用层与查询接口（已完成）

**目标：** 在已完成库存余额查询的基础上，增加低库存预警的只读查询能力，不改变入库、出库和库存写入事务。

**知识点：**

- 低库存预警是对 `stock_balance` 当前投影的查询，不应通过重新累加流水来代替实时余额读取。
- 预警阈值应来自明确的数据字段或统一配置，不能把阈值散落在页面代码中。
- 预警查询仍需经过 Service 权限校验、参数校验和统一 `AppError` 映射。

**实施任务：**

- 核对当前 Schema 和领域 DTO 是否已有安全的最低库存阈值来源；若没有，先采用计划允许的最小方案并记录边界，不擅自扩展复杂配置中心。
- 设计低库存查询 DTO、Repository 接口和 Service API，支持按仓库、产品关键字和分页查询。
- 实现 MySQL 查询：只返回当前库存低于阈值且仍处于有效状态的产品/仓库组合，并保留当前库存、阈值和更新时间。
- 为查询错误、空结果、权限拒绝、参数非法和 owner 销毁补充测试替身场景。

**验收标准：**

- 低库存查询不修改任何库存余额、库存流水或订单状态。
- 查询结果能够明确展示“当前库存、预警阈值、差额、产品和仓库”。
- Service、Repository 和真实 MySQL 查询边界清晰，测试程序通过后再进入页面开发。

### Day 29：低库存预警页面与主窗口接入（已完成）

**目标：** 将低库存查询接入 Qt Model/View 和现有导航，形成可演示的预警闭环。

**知识点：**

- 预警页面沿用 Loading / Ready / Empty / Error 四态和分页状态管理，不在 UI 层重新计算预警条件。
- 预警是库存查询的派生视图，页面刷新应通过 Service 获取最新结果，而不是复制库存数据。
- 主窗口只负责依赖注入、导航和权限入口控制，页面不直接持有数据库对象。

**实施任务：**

- 实现低库存表格模型和页面，展示产品、仓库、当前库存、阈值、差额和更新时间。
- 增加产品关键字、仓库筛选、搜索、清除、刷新、分页、空状态和错误提示。
- 在主窗口增加低库存预警入口，并根据现有权限模型控制可见性/可用性。
- 验证库存页面、低库存页面与入库/出库确认后的刷新行为不互相回归。

**测试任务：**

- ModelTester：行列数量、字段映射、空模型和分页数据。
- Presentation：首次加载、筛选回到第 1 页、空结果、错误状态、旧请求晚返回和页面销毁。
- 主窗口：有权限用户可进入，无权限用户不能进入；确认入库/出库后刷新能够显示新的预警状态。

**验收标准：**

- 用户可以在 UI 中查询低库存项目，并能定位到具体产品和仓库。
- 页面状态、筛选、分页和异步生命周期行为与库存页一致。
- 主窗口导航和权限控制无回归，相关构建与测试通过。

**完成记录：** 根据用户确认，低库存功能已完成并通过相关测试，采用嵌入现有 `InventoryPage` 的方式，通过低库存筛选控件复用库存查询、分页、状态管理和权限链路；未新增 `LowStockPage`，符合“低库存实时查询”而非独立预警管理中心的计划边界。
### Day 30：CSV 导出 MVP

**目标：** 按原计划完成标准 CSV 导出，优先支持审计日志和库存/低库存查询结果的可复现导出。

**知识点：**

- CSV 不是简单地用逗号拼接字符串：需要处理 UTF-8 BOM、RFC 4180 引号规则、换行和逗号。
- 用户可控文本必须防止 Excel 公式注入；导出过程不能把大数据量全部无边界加载到 UI 内存。
- 导出动作本身也应写入审计日志，记录操作人、导出对象、筛选条件和结果范围，但不能把敏感信息写入普通日志。

**实施任务：**

- 设计通用 CSV writer 或导出 Service，明确字段顺序、编码、转义和公式注入防护规则。
- 优先接入 AuditLog、Inventory 和低库存页面的“导出当前查询结果”能力；保留当前筛选条件和分页语义。
- 导出成功、取消、路径不可写、数据库查询失败和文件写入失败分别给出可理解的结果。
- 增加最小手动验收清单：Excel 打开、中文显示、逗号/换行/引号字段、以 `= + - @` 开头的文本、空结果。

**验收标准：**

- 生成的 CSV 能被 Excel 正确打开，中文不乱码，特殊字段不破坏列结构。
- 导出失败不会误报成功，且不会修改业务数据。
- 导出动作有对应审计记录；QXlsx 仍作为增强项，不阻塞 MVP。

> **后续顺序：** Day 30 之后进入“统计卡片 → 第 6 周收尾 → 第 7 周质量与性能”。在 AuditLog 验证、低库存查询和 CSV 边界完成前，不提前制作复杂看板、Qt Graphs 图表、扫码或 QXlsx。

