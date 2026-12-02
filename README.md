--- 
# 项目定位
这是一个基于QtWidget构建的MySQL作为数据库的仓库管理系统的客户端页面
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


