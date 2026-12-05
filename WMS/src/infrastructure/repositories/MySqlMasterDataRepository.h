#pragma once
#include "DatabaseTypes.h"
#include "IMasterDataRepository.h"
#include "Logger.h"
#include "Router.h"
#include <QHash>
#include <QObject>
#include <QUuid>
class MySqlMasterDataRepository : public IMasterDataRepository {

public:
    explicit MySqlMasterDataRepository(Router& router);
    ~MySqlMasterDataRepository() = default;
    // 列出所有单位(是否仅激活)
    void listUnits(bool activeOnly, QObject* owner, const UnitListCallback callback) override;
    // 列出所有分类(是否仅激活)
    void listCategories(bool activeOnly, QObject* owner, const CategoryListCallback callback) override;
    // 列出所有仓库(是否仅激活)
    void listWarehouses(bool activeOnly, QObject* owner, const WarehouseListCallback callback) override;
    // 映射数据库错误为应用错误
    static AppError mapDatabaseErrorToAppError(const DatabaseError& error);

private:
    static int UnitColumnCount; // 单位列数
    static int CategoryColumnCount; // 分类列数
    static int WarehouseColumnCount; // 仓库列数
    Router& router_; // 结果路由中间层
    LogContext log_ { Logger::instance(), QStringLiteral("MySqlMasterDataRepository") }; // 日志上下文
};