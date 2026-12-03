--- 
# 项目定位
这是一个基于QtWidget构建的MySQL作为数据库的仓库管理系统的客户端页面
---
# 正在进行的更改：
1. 将当前的分层依赖关系重构：当前为infrastructure、application -> core；导致了main.cpp中必须创建databaseExecutor交给repository们，然后再将repository们交给services，再将services交给mainwindow，极其臃肿；需要更改为：application->infrastracture->core的依赖顺序
2. 使用统一的管理器ServiceManager来管理Services
3. 创建对应的ServiceFactory以及RepositoryFactory工厂，创建对应的对象；
4. 更改各层的生命周期管理，使用智能指针管理生命周期，然后main中使用栈对象
--- 
# 项目架构
项目的分层架构为：
  1. **前端页面**前端Widget(ui文件+C++)构建的页面:
    - 例如Mainwindow主页面
    - 各种Dialog页面如InboundEditDialog等
    - 各个页面page例如LoginPage等
    - 表QTableView使用的C++QAbstractTableModel如OutboundTableModel等、
  2. **服务层**为前端页面提供的Services:
    - 审计AuditLogService
    - 登录AuthService
    - 产品ProductService
    - 入库InboundService
    - 出库OutboundService
    - 库存InventoryService
    - 各种Repository层的抽象接口，例如IAuditLogRepository
    - 用于测试的FakeRepository，例如FakeInboundRepository
  3. **核心层**：为Service对接数据库的Reppsitories、数据库配置、登录校验：
    - 配置层：
      1. 配置管理器ConfigManager管理DatabaseConfig以及LoginConfig
      2. 配置加载器DatabaseConfigLoader、LoginConfigLoader以及通用配置读取器IniHelper
    - 对接Service的Repository层：
      1. 对接AuditLogService的MySqlAuditLogRepository层
      2. 对接AuthService的MySqlAuthRepository层
      3. 对接出库、入库的MySqlOutboundRepository、MySqlInboundRepository
      4. 对接库存InventoryService的MySqlInventoryRepository
      5. 查询数据库的基础数据的MySqlMasterDataRepository，查询类如分类、单位、仓库
      6. 对接产品的MySqlProductRepository层
    - 数据库执行层：
      1. DatabaseExecutor创建并分发数据库相关的任务,管理数据库任务的分发以及DatabaseWorker以及工作线程的生命周期
      2. DatabaseExecutor执行数据库各种语句、事务，管理数据库的连接的生命周期（开启和关闭）
    - 登录校验层Security:
      1. 会话管理层SessionManager
      2. 加密哈希PasswordHasher
  4. 数据库设置脚本：
    - 数据库回滚脚本
    - 数据库初始化设置脚本
    - 数据库初始化完成校验脚本
# 项目目录图
```
```
```
```
顶层CMakeLists.txt
1. src目录：
  - application，存放security、services
  - core，存放repository抽象接口以及纯数据types以及config
  -infrastracture，存放database、repositories
  - presentation，存放dialogs、models、pages以及主窗口mainWindow
2. sql目录：存放数据库初始化、回滚、验证sql脚本
3. tests目录：存放各种测试，例如test_presentation

# 大量数据下的AbstractModel设计
注：当前尚未实现大量数据下的优化设计……

# 生命周期管理
- 由于在main.cpp中创建MainWindow，需要保证各个对象的生命周期,所以将ServiceManager作为栈对象，生命顺序在MainWindow之前，保证MainWindow先于ServiceManager析构，不会有悬空调用manager的风险
- ServiceManager中各个Service使用智能指针管理，使用vector存储，manager为栈对象时析构将会自动析构各个Service
- 各个Service内部使用智能指针包装Repository*，析构时自动释放Repository对象
- 工厂RepositoryFactory创建对应Repository的对象指针，并将指针交给各个Service，Service直接获取对象的所有权，管理其生命周期
- 添加ServiceFactory创建Service对象指针IService*，然后交给ServiceManager进行管理生命周期

# MySQL事务的回滚逻辑以及并发




