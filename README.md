--- 
# 项目定位
这是一个基于QtWidget构建的MySQL作为数据库的仓库管理系统的客户端页面
---
# 后续的更改：
- 添加库存的扇形图显示以及库存告警
- 添加审计日志的ListView显示


---

# 完成的更改
- 添加大量数据下的AbstractModel的优化设计:
  - 添加windowcache缓存页数据机制，减少查询次数；
  - 设置setForwardOnly(true)，不缓存结果集，减少查询时间；
  - 删除每次重新加载页面就重新加载categoryoptions的冗余查询以及修正pagenavigator中的setValue()以及setRange的顺序

- 重构各层的信号机制、回调机制、结果返回机制
- 使用lambda函数包装信号发送器，交给统一的router进行对应的repository的信号发送（router和repository都在主线程），然后service连接指定的repository的信号槽进行结果校验处理，然后发送信号将结果交给page进行显示
- 在repository层添加中间层进行管理数据库执行结果：中间层使用一个QHash<QUuid,IRepository*（借用指针）>存储对应任务（结果）以及repository的关联，然后通过信号槽进行发送结果给对应的repository，这样repository不需要保存一个pendingRequest以及executor；由这个中间层管理executor生命周期，然后repository内部创建数据库任务给中间层，然后中间层提交给executor执行，中间层后面收到结果信号后将结果发送给对应的repository即可;
- 添加全局的Logger(复用我的其他仓库里面的日志)
- 将当前的分层依赖关系重构：当前为infrastructure、application -> core；导致了main.cpp中必须创建databaseExecutor交给repository们，然后再将repository们交给services，再将services交给mainwindow，极其臃肿；需要更改为：application->infrastracture->core的依赖顺序
- 使用统一的管理器ServiceManager来管理Services
- 创建对应的ServiceFactory以及RepositoryFactory工厂，创建对应的对象；
- 更改各层的生命周期管理，使用智能指针管理生命周期，然后main中使用栈对象
--- 
# 项目架构
项目的分层架构为：
1. **前端页面**前端Widget(ui文件+C++)构建的页面:
    - 例如Mainwindow主页面
    - 各种Dialog页面如InboundEditDialog等
    - 各个页面page例如LoginPage等
    - 表QTableView使用的C++QAbstractTableModel如OutboundTableModel等、以及windowCache缓存
2. **应用层**为前端页面提供的Services、配置管理以及会话:
    - 抽象接口IService
    - 审计AuditLogService
    - 登录AuthService
    - 产品ProductService
    - 入库InboundService
    - 出库OutboundService
    - 库存InventoryService
    - 各种Repository层的抽象接口，例如IAuditLogRepository
    - 用于测试的FakeRepository，例如FakeInboundRepository
    - 用于创建各个Service的ServiceFactory
    - 管理所有的Service生命周期的ServiceManager
    - Config管理以及加载器：
      - ConfigManager
      - DatabaseConfigLoader
      - LoginConfigLoader
      - IniHelper
    - Security:
      - 会话管理层SessionManager
      - 加密哈希PasswordHasher

3. **核心层**：为Service对接数据库的Reppsitories、数据库配置、登录校验：
    - 对接Service的Repository层：
      1. 对接AuditLogService的MySqlAuditLogRepository层
      2. 对接AuthService的MySqlAuthRepository层
      3. 对接出库、入库的MySqlOutboundRepository、MySqlInboundRepository
      4. 对接库存InventoryService的MySqlInventoryRepository
      5. 查询数据库的基础数据的MySqlMasterDataRepository，查询类如分类、单位、仓库
      6. 对接产品的MySqlProductRepository层
      7. 创建各个MySqlRepository的MySqlRepositoryFactory工厂
    - 数据库执行层：
      1. DatabaseExecutor创建并分发数据库相关的任务,管理数据库任务的分发以及DatabaseWorker以及工作线程的生命周期
      2. DatabaseExecutor执行数据库各种语句、事务，管理数据库的连接的生命周期（开启和关闭）
      3. Router对接repository以及DatabaseExecutor，管理任务以及任务完成的结果信号发送
      > 当前的设计是：executor不分辨任务的类型（例如列出入库 / 更改订单信息等），只负责调度Worker执行数据库任务；
      > 然后Repository将创建的数据库任务(包含信号发送lambda函数)进行提交给Router，由Router管理`QHash<QUuid,std::function<void(const DatabaseResult&)>>`表，当executor发送任务完成信号时，router取出对应的任务id的emitter进行发送结果信号，然后交给对应的service进行结果校验，然后service再将结果信号转发给page进行显示
      -全局日志Logger:Logger单例 
4. 数据库设置脚本：
    - 数据库回滚脚本
    - 数据库初始化设置脚本
    - 数据库初始化完成校验脚本
# 项目目录：
```
```
顶层CMakeLists.txt
1. src目录：
- application，存放security、services、config加载器
  - core，存放repository抽象接口以及纯数据types以及config
  -infrastracture，存放database、repositories、Logger
  - presentation，存放dialogs、models、pages以及主窗口mainWindow
2. sql目录：存放数据库初始化、回滚、验证sql脚本
3. tests目录：存放各种测试，例如test_presentation

# 大量数据下的AbstractModel设计
**当前完成了部分数据库数据以及分页结果查询的优化**：
- 当前的设计是分页展示数据，所以在大数据下的model设计中，主要优化点是在数据库查询速度以及查询次数上，**尽量减少查询、提高速度**。
- 数据库驱动方面，使用setForwardOnly(true)（当前不需要缓存的结果集），数据库不会缓存结果集，优化查询的效率；
- 前端的页面存储方面，使用windowCache存储当前的分页数据，内部管理了4个分页数据的缓存，减少每跳转一页就进行一次查询的消耗
- 删除每重新加载一次页面就重新加载categoryoptions的冗余查询

# 生命周期管理
- 由于在main.cpp中创建MainWindow，需要保证各个对象的生命周期,所以将ServiceManager作为栈对象，生命顺序在MainWindow之前，保证MainWindow先于ServiceManager析构，不会有悬空调用内部借用的service指针的风险
- ServiceManager中各个Service使用智能指针管理，使用vector存储，manager为栈对象时析构将会自动析构各个Service
- 各个Service内部使用智能指针包装Repository*，析构时自动释放Repository对象
- 工厂RepositoryFactory创建对应Repository的对象指针，并将指针交给各个Service，Service直接获取对象的所有权，管理其生命周期
- 添加ServiceFactory创建Service对象指针IService*，然后交给ServiceManager进行管理生命周期
- worker生命周期由executor管理，executor使用智能指针管理worker生命周期，析构时自动释放worker
- executor生命周期由router进行管理

# 数据库工作线程的执行：
使用单提交线程（GUI主线程） + 单工作线程进行操作：入队和提交线程的关闭无需进行互斥（不会出现关闭和入队检查前后关闭标志不一致的竞态问题）；
GUI线程提交任务给工作线程，工作线程执行完毕后将结果信号层层上报发送给GUI线程中的page层进行显示；
