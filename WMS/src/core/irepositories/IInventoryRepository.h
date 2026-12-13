// 库存
#pragma once
#include <QDateTime>
#include <QObject>
#include <QString>
#include <QUuid>
#include "AppError.h"
#include "InventoryDto.h"
#include "PageDto.h"
struct BalancePageResult
{
    bool success{false};
    PageResult<InventoryBalanceListItemDto> page;
    std::optional<AppError> error;
};
struct MovementPageResult
{
    bool success{false};
    PageResult<InventoryMovementListItemDto> page;
    std::optional<AppError> error;
};

class IInventoryRepository : public QObject
{
    Q_OBJECT
public:
    explicit IInventoryRepository(QObject* parent = nullptr)
        : QObject(parent) {
    }
    ~IInventoryRepository() override = default;
    // 列出余额
    virtual void listBalances(const InventoryBalanceFilter& filter,
                              const PageRequest& request,
                              QUuid opRequestId) = 0; // 查询库存余额
    // 列出流水
    virtual void listMovements(const InventoryMovementQuery& query,
                               const PageRequest& request,
                               QUuid opRequestId) = 0; // 查询库存流水

signals:
    // 库存余额分页结果
    void balancesListed(QUuid opRequestId, const BalancePageResult& result);
    // 库存流水分页结果
    void movementsListed(QUuid opRequestId, const MovementPageResult& result);
};
