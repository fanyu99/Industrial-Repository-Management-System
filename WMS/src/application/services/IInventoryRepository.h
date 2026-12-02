// 库存
#pragma once
#include <QDateTime>
#include <QString>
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

class IInventoryRepository
{
public:
    using BalancePageCallback = std::function<void(BalancePageResult)>;
    using MovementPageCallback = std::function<void(MovementPageResult)>;
    virtual ~IInventoryRepository() = default;
    // 列出余额
    virtual void listBalances(const InventoryBalanceFilter& filter,
                              const PageRequest& request,
                              QObject* owner,
                              BalancePageCallback callback) = 0; // 查询库存余额
    // 列出流水
    virtual void listMovements(const InventoryMovementQuery& query,
                               const PageRequest& request,
                               QObject* owner,
                               MovementPageCallback callback) = 0; // 查询库存流水
};
