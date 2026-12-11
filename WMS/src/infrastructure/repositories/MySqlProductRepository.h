// 真实的MySqlProductRepository
#pragma once
#include "AppError.h"
#include "DatabaseTypes.h"
#include "IProductRepository.h"
#include "Logger.h"
#include "PageDto.h"
#include "Router.h"
#include <QObject>
#include <QString>
#include <QUuid>
#include <optional>
#include <utility>

class MySqlProductRepository : public IProductRepository {
public:
  explicit MySqlProductRepository(Router &router);
  ~MySqlProductRepository() override = default;

  // 列出产品
  void listProducts(const ProductFilter &filter, const PageRequest &request,
                    QUuid opRequestId) override;
  // 列出产品选项(默认仅激活)
  void listProductOptions(QUuid opRequestId, bool activeOnly = true) override;
  // 通过编码查找产品
  void findByCode(const QString &code, QUuid opRequestId) override;
  // 创建产品
  void createProduct(const Product &product, const AuditContext &auditContext,
                     QUuid opRequestId) override;
  // 更新产品
  void updateProduct(const Product &product, const AuditContext &auditContext,
                     QUuid opRequestId) override;
  // 设置产品状态
  void setProductActive(quint32 id, bool active,
                        const AuditContext &auditContext,
                        QUuid opRequestId) override;

  // 将数据库错误映射为应用错误
  static AppError mapDatabaseErrorToAppError(const DatabaseError &error);
private:
  // 按ID查找产品的用途,决定查询完成后发出哪个信号
  enum class FindByIdPurpose {
    Created,   // 创建成功后读取新行
    Updated,   // 更新成功后读取新行
    ActiveSet  // 状态设置成功后读取新行
  };
  // 提交按ID查找产品的任务,结果通过指定信号发出
  void submitFindById(quint32 id, QUuid opRequestId, FindByIdPurpose purpose);
  // 将查找产品的数据库结果映射为操作结果
  ProductOperationResult mapFindResult(const DatabaseResult &result,
                                       const QString &operation) const;
  // 映射产品行到产品
  static std::optional<Product> mapProductRow(const QStringList &columns,
                                              const QVariantList &row);
  Router &router_;
  // 日志上下文
  LogContext log_ { Logger::instance(),
                    QStringLiteral("MySqlProductRepository") };
};
