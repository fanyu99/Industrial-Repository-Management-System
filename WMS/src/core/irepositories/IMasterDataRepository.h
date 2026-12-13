#pragma once
#include "MasterDataDto.h"
#include <QObject>
#include <QString>
#include <QUuid>
class IMasterDataRepository : public QObject {
    Q_OBJECT
public:
    explicit IMasterDataRepository(QObject* parent = nullptr)
        : QObject(parent) {
    }
    ~IMasterDataRepository() override = default;
    // 列出所有单位(是否只展示活跃)
    virtual void listUnits(bool activeOnly, QUuid opRequestId) = 0;
    // 列出所有分类(是否只展示活跃)
    virtual void listCategories(bool activeOnly, QUuid opRequestId) = 0;
    // 列出所有仓库(是否只展示活跃)
    virtual void listWarehouses(bool activeOnly, QUuid opRequestId) = 0;

signals:
    // 单位列表结果
    void unitsListed(QUuid opRequestId, const UnitListResult& result);
    // 分类列表结果
    void categoriesListed(QUuid opRequestId, const CategoryListResult& result);
    // 仓库列表结果
    void warehousesListed(QUuid opRequestId, const WarehouseListResult& result);
};
