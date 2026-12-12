#include "MySqlProductRepository.h"
#include "MySqlAuditLogRepository.h"
MySqlProductRepository::MySqlProductRepository(Router &router)
    : router_(router) {}
// 提交按ID查找产品的任务,查询结果按用途通过对应信号发出
void MySqlProductRepository::submitFindById(quint32 id, QUuid opRequestId,
                                            FindByIdPurpose purpose) {
  // 按用途发出失败结果
  auto emitError = [this, opRequestId, purpose](const AppError &error) {
    switch (purpose) {
    case FindByIdPurpose::Created:
      emit productCreated(opRequestId,
                          ProductOperationResult{false, std::nullopt, error});
      break;
    case FindByIdPurpose::Updated:
      emit productUpdated(opRequestId,
                          ProductOperationResult{false, std::nullopt, error});
      break;
    case FindByIdPurpose::ActiveSet:
      emit productActiveSet(opRequestId, error);
      break;
    }
  };
  // 校验参数
  if (id == 0) {
    emitError(AppError{AppErrorCategory::Validation,
                       AppErrorCode::InvalidProduct,
                       QStringLiteral("产品ID无效")});
    return;
  }
  // 创建查询语句
  DatabaseStatement statement;
  statement.type = StatementType::Query;
  statement.sql =
      QStringLiteral(" SELECT id, code, name, category_id, unit_id, "
                     "specification, safety_stock, is_active as active FROM "
                     "products WHERE id = :id LIMIT 1 ");
  statement.parameters.insert("id", id); // 绑定ID
  // 创建数据库任务
  DatabaseTask task;
  task.requestId = QUuid::createUuid();
  task.type = DatabaseTaskType::Single;
  task.statements.append(statement);
  // 构造信号发射器,查询完成后按用途发出对应结果
  SignalEmitter emitter = [this, opRequestId,
                           purpose](const DatabaseResult &result) {
    const ProductOperationResult found =
        mapFindResult(result, QStringLiteral("findById"));
    switch (purpose) {
    case FindByIdPurpose::Created:
      // 如果查询失败,直接发出创建失败
      if (found.error.has_value()) {
        emit productCreated(opRequestId, found);
        return;
      }
      // 如果创建成功但未读取到产品
      if (!found.product.has_value()) {
        emit productCreated(
            opRequestId,
            ProductOperationResult{false, std::nullopt,
                                   AppError::repositoryFailure(QStringLiteral(
                                       "数据库产品创建成功但读取失败"))});
        return;
      }
      // 发出创建成功结果
      emit productCreated(opRequestId, found);
      return;
    case FindByIdPurpose::Updated:
      // 如果查询失败,直接发出更新失败
      if (found.error.has_value()) {
        emit productUpdated(opRequestId, found);
        return;
      }
      // 如果更新成功但未读取到产品
      if (!found.product.has_value()) {
        emit productUpdated(
            opRequestId,
            ProductOperationResult{false, std::nullopt,
                                   AppError{AppErrorCategory::Validation,
                                            AppErrorCode::ProductNotFound,
                                            QStringLiteral("产品不存在")}});
        return;
      }
      // 发出更新成功结果
      emit productUpdated(opRequestId, found);
      return;
    case FindByIdPurpose::ActiveSet:
      // 如果查询失败,直接发出状态设置失败
      if (found.error.has_value()) {
        emit productActiveSet(opRequestId, found.error);
        return;
      }
      // 如果设置成功但未读取到产品
      if (!found.product.has_value()) {
        emit productActiveSet(opRequestId,
                              AppError{AppErrorCategory::Validation,
                                       AppErrorCode::ProductNotFound,
                                       QStringLiteral("产品不存在")});
        return;
      }
      // 发出设置成功结果
      emit productActiveSet(opRequestId, std::nullopt);
      return;
    }
  };
  // 提交任务与信号发射器到Router
  router_.submit(task, this, std::move(emitter));
}

// 列出产品
void MySqlProductRepository::listProducts(const ProductFilter &filter,
                                          const PageRequest &request,
                                          QUuid opRequestId) {
  // 创建事务型语句(一句查总数,一句查分页数据)
  DatabaseTask task;
  task.type = DatabaseTaskType::Transaction;
  task.requestId = QUuid::createUuid();
  // 构建查询语句
  // 构建where条件
  QStringList whereConditions;               // 查询条件where
  QVariantMap parametersMap;                 // 参数映射
  if (!filter.keyword.trimmed().isEmpty()) { // 关键字条件
    whereConditions << QStringLiteral(
        "(p.code LIKE :keyword OR p.name LIKE :keyword OR p.specification LIKE "
        ":keyword)");
    parametersMap.insert("keyword", "%" + filter.keyword.trimmed() + "%");
  }
  if (filter.categoryId.has_value()) { // 分类条件
    whereConditions << QStringLiteral("p.category_id = :categoryId");
    parametersMap.insert("categoryId", filter.categoryId.value());
  }
  if (filter.active.has_value()) { // 状态条件
    whereConditions << QStringLiteral("p.is_active = :active");
    parametersMap.insert("active", filter.active.value());
  }
  // 拼接where条件
  QString whereResult;
  if (!whereConditions.isEmpty()) {
    whereResult = QStringLiteral("WHERE ") + whereConditions.join(" AND ");
  }
  // 1.查询总记录数
  DatabaseStatement statement1;
  statement1.type = StatementType::Query;
  statement1.sql =
      QStringLiteral("SELECT COUNT(*) as total FROM products p ") + whereResult;
  statement1.parameters = parametersMap;
  task.statements.append(statement1);
  // 2.查询分页数据
  DatabaseStatement statement2;
  statement2.type = StatementType::Query;
  statement2.sql =
      QStringLiteral(
          "SELECT p.id AS id,p.code AS code ,p.name AS name ,p.category_id AS "
          "category_id,c.name AS category_name,p.unit_id AS unit_id,u.name AS "
          "unit_name,p.specification AS specification,p.safety_stock AS "
          "safety_stock, p.is_active AS active FROM products p JOIN categories "
          "c ON c.id = p.category_id JOIN units u ON u.id = p.unit_id ") +
      whereResult +
      QStringLiteral(" ORDER BY p.id ASC LIMIT :limit OFFSET :offset ");
  statement2.parameters = parametersMap;
  statement2.parameters.insert("limit", request.pageSize);
  statement2.parameters.insert("offset", (request.page - 1) * request.pageSize);
  task.statements.append(statement2);

  // 构造信号发射器,处理查询结果
  SignalEmitter emitter = [this, request,
                           opRequestId](const DatabaseResult &result) {
    // 如果查询失败
    if (!result.isSucceeded()) {
      log_.error(QStringLiteral("listProducts 数据库任务失败: %1 %2")
                     .arg(result.error.message, result.error.databaseText));
      emit productsListed(
          opRequestId,
          ProductPageResult{
              false, {}, mapDatabaseErrorToAppError(result.error)});
      return;
    }
    // 如果查询结果小于2,说明查询失败,返回结果
    if (result.statementResults.size() != 2) {
      emit productsListed(
          opRequestId,
          ProductPageResult{false,
                            {},
                            AppError::repositoryFailure(
                                QStringLiteral("查询产品相关信息失败"))});
      return;
    }
    // 查询成功
    const auto &countResult = result.statementResults[0]; // 获取总记录数
    if (countResult.rows.isEmpty() || countResult.columns.size() != 1 ||
        countResult.rows.constFirst().isEmpty()) { // 如果获取的总记录数的结果空
      emit productsListed(
          opRequestId,
          ProductPageResult{false,
                            {},
                            AppError::repositoryFailure(
                                QStringLiteral("查询产品总数结果为空/异常"))});
      return;
    }
    int total = countResult.rows.constFirst().value(0).toInt(); // 获取总记录数
    const auto &pageResult = result.statementResults[1]; // 获取分页数据
    QVector<ProductListItemDto> items;                   // 分页产品列表
    for (int i = 0; i < pageResult.rows.size(); ++i) {
      const auto &row = pageResult.rows[i];
      ProductListItemDto dto; // 产品传输DTO
      // 遍历列,对应列的值赋值
      if (row.size() != pageResult.columns.size()) {
        emit productsListed(
            opRequestId,
            ProductPageResult{false,
                              {},
                              AppError::repositoryFailure(
                                  QStringLiteral("产品分页数据列数不匹配"))});
        return;
      }
      for (int j = 0; j < pageResult.columns.size(); ++j) {
        const QString &colName = pageResult.columns[j];
        if (colName == "id") {
          dto.id = row[j].toUInt();
        } else if (colName == "code") {
          dto.code = row[j].toString();
        } else if (colName == "name") {
          dto.name = row[j].toString();
        } else if (colName == "category_name") {
          dto.categoryName = row[j].toString();
        } else if (colName == "unit_name") {
          dto.unitName = row[j].toString();
        } else if (colName == "specification") {
          dto.specification = row[j].toString();
        } else if (colName == "safety_stock") {
          dto.safetyStock = row[j].toInt();
        } else if (colName == "active") {
          dto.active = row[j].toBool();
        } else if (colName == "category_id") {
          dto.categoryId = row[j].toUInt();
        } else if (colName == "unit_id") {
          dto.unitId = row[j].toUInt();
        }
      }
      if (dto.id == 0 || dto.code.trimmed().isEmpty() ||
          dto.name.trimmed().isEmpty() ||
          dto.categoryName.trimmed().isEmpty() ||
          dto.unitName.trimmed().isEmpty() || dto.safetyStock < 0 ||
          dto.categoryId == 0 || dto.unitId == 0) {
        emit productsListed(
            opRequestId,
            ProductPageResult{false,
                              {},
                              AppError::repositoryFailure(
                                  QStringLiteral("产品分页数据映射异常"))});
        return;
      }
      items.append(dto);
    }
    // 封装最后的分页数据并发出结果
    PageResult<ProductListItemDto> page;
    page.items = std::move(items);
    page.total = total;
    page.page = request.page;
    page.pageSize = request.pageSize;
    emit productsListed(opRequestId,
                        ProductPageResult{true, page, std::nullopt});
  };
  // 提交任务与信号发射器到执行器Executor
  router_.submit(task, this, std::move(emitter));
}
// 列出产品选项(默认仅激活)
void MySqlProductRepository::listProductOptions(QUuid opRequestId,
                                                bool activeOnly) {
  // 构建任务
  DatabaseStatement statement;
  statement.type = StatementType::Query;
  statement.sql = QStringLiteral("SELECT id,code,name FROM products ");
  if (activeOnly) {
    statement.sql += QStringLiteral("WHERE is_active = :activeOnly ");
    statement.parameters.insert("activeOnly", activeOnly);
  }
  statement.sql += QStringLiteral("ORDER BY name,code ASC");
  DatabaseTask task;
  task.type = DatabaseTaskType::Single;
  task.statements.append(statement);
  task.requestId = QUuid::createUuid();

  // 构造信号发射器,处理查询结果
  SignalEmitter emitter = [this, opRequestId](const DatabaseResult &result) {
    if (!result.isSucceeded()) {
      log_.error(QStringLiteral("listProductOptions 数据库任务失败: %1 %2")
                     .arg(result.error.message, result.error.databaseText));
      emit productOptionsLoaded(
          opRequestId,
          ProductOptionsResult{
              false, {}, mapDatabaseErrorToAppError(result.error)});
      return;
    }
    if (result.statementResults.isEmpty()) {
      emit productOptionsLoaded(
          opRequestId,
          ProductOptionsResult{
              false,
              {},
              AppError::repositoryFailure(QStringLiteral("产品选项结果为空"))});
      return;
    }
    const auto statementResult = result.statementResults.constFirst();
    // 如果没有找到结果
    if (statementResult.rows.isEmpty()) {
      emit productOptionsLoaded(opRequestId,
                                ProductOptionsResult{true, {}, std::nullopt});
      return;
    }
    // 获取最后结果
    QVector<ProductOptionDto> productOptions;
    for (const auto &row : statementResult.rows) {
      ProductOptionDto dto;
      dto.id = row[0].toUInt();
      dto.code = row[1].toString();
      dto.name = row[2].toString();
      productOptions.append(dto);
    }
    emit productOptionsLoaded(
        opRequestId, ProductOptionsResult{true, productOptions, std::nullopt});
  };
  // 提交任务与信号发射器到Router
  router_.submit(task, this, std::move(emitter));
}
// 通过编码查找产品
void MySqlProductRepository::findByCode(const QString &code,
                                        QUuid opRequestId) {
  auto normalCode = code.trimmed();
  if (normalCode.isEmpty()) {
    emit productFound(
        opRequestId,
        ProductOperationResult{false, std::nullopt,
                               AppError{AppErrorCategory::Validation,
                                        AppErrorCode::InvalidProduct,
                                        QStringLiteral("产品编码无效")}});
    return;
  }
  // 包装任务
  DatabaseStatement statement;
  statement.type = StatementType::Query;
  statement.sql =
      QStringLiteral(" SELECT id, code, name, category_id, unit_id, "
                     "specification, safety_stock, is_active as active FROM "
                     "products WHERE code = :code LIMIT 1 ");
  statement.parameters.insert("code", normalCode);

  DatabaseTask task;
  task.requestId = QUuid::createUuid();
  task.type = DatabaseTaskType::Single;
  task.statements.append(statement);
  // 构造信号发射器,处理查询结果
  SignalEmitter emitter = [this, opRequestId](const DatabaseResult &result) {
    emit productFound(opRequestId,
                      mapFindResult(result, QStringLiteral("findByCode")));
  };
  // 提交任务与信号发射器到Router
  router_.submit(task, this, std::move(emitter));
}
//  创建产品
void MySqlProductRepository::createProduct(const Product &product,
                                           const AuditContext &auditContext,
                                           QUuid opRequestId) {
  if (!product.isValid()) {
    emit productCreated(
        opRequestId,
        ProductOperationResult{false, std::nullopt,
                               AppError{AppErrorCategory::Validation,
                                        AppErrorCode::InvalidProduct,
                                        QStringLiteral("产品信息无效")}});
    return;
  }
  // 构建产品编码生成语句
  DatabaseStatement statementGenCode;
  statementGenCode.type = StatementType::Command;
  statementGenCode.sql =
      QStringLiteral("SET @gen_product_code = CONCAT('P', LPAD(COALESCE("
                     "(SELECT MAX(CAST(SUBSTRING(code, 2) AS UNSIGNED)) FROM "
                     "products), 0) + 1, 4, '0'))");

  // 创建产品插入语句
  DatabaseStatement statement;
  statement.type = StatementType::Command;
  statement.sql = QStringLiteral(
      "INSERT INTO products(code, name, category_id, unit_id, specification, "
      "safety_stock, is_active) VALUES (CASE WHEN :code = '' THEN "
      "@gen_product_code ELSE :code END, :name, :category_id, :unit_id, "
      ":specification, :safety_stock, :is_active)");
  statement.parameters.insert("code", product.code);
  statement.parameters.insert("name", product.name);
  statement.parameters.insert("category_id", product.categoryId);
  statement.parameters.insert("unit_id", product.unitId);
  statement.parameters.insert("specification", product.specification);
  statement.parameters.insert("safety_stock", product.safetyStock);
  statement.parameters.insert("is_active", product.active);

  // 保存新插入的产品ID
  DatabaseStatement statementSaveId;
  statementSaveId.type = StatementType::Command;
  statementSaveId.sql =
      QStringLiteral("SET @new_product_id = LAST_INSERT_ID()");

  // 审计日志写入语句
  DatabaseStatement statementAudit;
  statementAudit.type = StatementType::Command;
  statementAudit.sql =
      QStringLiteral("INSERT INTO audit_logs "
                     "(operator_id, username, action, target_type, target_id, "
                     "detail, created_at) "
                     "SELECT :operatorId, u.username, 'create', 'product', "
                     "CAST(@new_product_id AS CHAR), "
                     "JSON_OBJECT('module', 'product', 'code', :code, 'name', "
                     ":name, 'action', 'create'), "
                     "CURRENT_TIMESTAMP(3) "
                     "FROM users u "
                     "WHERE u.id = :operatorId");
  statementAudit.parameters.insert("operatorId", auditContext.operatorId);
  statementAudit.parameters.insert("code", product.code);
  statementAudit.parameters.insert("name", product.name);

  // 包装事务型任务
  DatabaseTask task;
  task.requestId = QUuid::createUuid();
  task.type = DatabaseTaskType::Transaction;
  task.statements.append(statementGenCode);
  task.statements.append(statement);
  task.statements.append(statementSaveId);
  task.statements.append(statementAudit);
  // 构造信号发射器,处理任务结果
  SignalEmitter emitter = [this, opRequestId](const DatabaseResult &result) {
    // 如果语句失败
    if (!result.isSucceeded()) {
      log_.error(QStringLiteral("createProduct 数据库任务失败: %1 %2")
                     .arg(result.error.message, result.error.databaseText));
      emit productCreated(
          opRequestId,
          ProductOperationResult{false, std::nullopt,
                                 mapDatabaseErrorToAppError(result.error)});
      return;
    }
    // 校验语句数量
    if (result.statementResults.size() != 4) {
      emit productCreated(
          opRequestId,
          ProductOperationResult{false, std::nullopt,
                                 AppError::repositoryFailure(QStringLiteral(
                                     "创建产品事务结果数量异常"))});
      return;
    }

    // 校验产品插入
    const auto &insertResult = result.statementResults[1];
    if (insertResult.affectedRows != 1) {
      emit productCreated(
          opRequestId,
          ProductOperationResult{false, std::nullopt,
                                 AppError::repositoryFailure(QStringLiteral(
                                     "数据库产品创建影响行数异常"))});
      return;
    }
    const auto lastInsertId = insertResult.lastInsertId.toUInt();
    if (lastInsertId == 0) {
      emit productCreated(
          opRequestId,
          ProductOperationResult{false, std::nullopt,
                                 AppError::repositoryFailure(
                                     QStringLiteral("数据库产品创建失败"))});
      return;
    }

    // 校验审计日志写入
    const auto &auditResult = result.statementResults[3];
    if (auditResult.affectedRows != 1) {
      emit productCreated(
          opRequestId,
          ProductOperationResult{false, std::nullopt,
                                 AppError::repositoryFailure(QStringLiteral(
                                     "创建产品审计日志写入异常"))});
      return;
    }

    // 通过查找ID,读取创建后的产品信息
    submitFindById(lastInsertId, opRequestId, FindByIdPurpose::Created);
  };
  // 提交任务与信号发射器到Router
  router_.submit(task, this, std::move(emitter));
}

// 更新产品
void MySqlProductRepository::updateProduct(const Product &product,
                                           const AuditContext &auditContext,
                                           QUuid opRequestId) {
  if (!product.isValid() || product.id == 0) {
    emit productUpdated(
        opRequestId,
        ProductOperationResult{false, std::nullopt,
                               AppError{AppErrorCategory::Validation,
                                        AppErrorCode::InvalidProduct,
                                        QStringLiteral("产品信息无效")}});
    return;
  }
  // 创建更新语句
  DatabaseStatement statement;
  statement.type = StatementType::Command;
  statement.sql = QStringLiteral(
      "UPDATE products SET name = :name,category_id = :category_id,code = "
      ":code, unit_id = :unit_id, specification = :specification, safety_stock "
      "= :safety_stock, is_active = :is_active WHERE id = :id");
  statement.parameters.insert("id", product.id);
  statement.parameters.insert("name", product.name);
  statement.parameters.insert("category_id", product.categoryId);
  statement.parameters.insert("code", product.code);
  statement.parameters.insert("unit_id", product.unitId);
  statement.parameters.insert("specification", product.specification);
  statement.parameters.insert("safety_stock", product.safetyStock);
  statement.parameters.insert("is_active", product.active);

  // 审计日志写入语句
  DatabaseStatement statementAudit;
  statementAudit.type = StatementType::Command;
  statementAudit.sql =
      QStringLiteral("INSERT INTO audit_logs "
                     "(operator_id, username, action, target_type, target_id, "
                     "detail, created_at) "
                     "SELECT :operatorId, u.username, 'update', 'product', "
                     "CAST(:targetId AS CHAR), "
                     "JSON_OBJECT('module', 'product', 'code', :code, 'name', "
                     ":name, 'action', 'update'), "
                     "CURRENT_TIMESTAMP(3) "
                     "FROM users u "
                     "WHERE u.id = :operatorId");
  statementAudit.parameters.insert("operatorId", auditContext.operatorId);
  statementAudit.parameters.insert("targetId", product.id);
  statementAudit.parameters.insert("code", product.code);
  statementAudit.parameters.insert("name", product.name);

  // 包装事务型任务
  DatabaseTask task;
  task.requestId = QUuid::createUuid();
  task.type = DatabaseTaskType::Transaction;
  task.statements.append(statement);
  task.statements.append(statementAudit);
  // 构造信号发射器,处理任务结果
  SignalEmitter emitter = [this, opRequestId,
                           product](const DatabaseResult &result) {
    // 校验参数
    if (!result.isSucceeded()) {
      log_.error(QStringLiteral("updateProduct 数据库任务失败: %1 %2")
                     .arg(result.error.message, result.error.databaseText));
      emit productUpdated(
          opRequestId,
          ProductOperationResult{false, std::nullopt,
                                 mapDatabaseErrorToAppError(result.error)});
      return;
    }
    if (result.statementResults.size() != 2) {
      emit productUpdated(
          opRequestId,
          ProductOperationResult{false, std::nullopt,
                                 AppError::repositoryFailure(QStringLiteral(
                                     "更新产品事务结果数量异常"))});
      return;
    }

    // 校验产品更新
    const auto &updateResult = result.statementResults[0];
    if (updateResult.affectedRows > 1) {
      emit productUpdated(
          opRequestId,
          ProductOperationResult{false, std::nullopt,
                                 AppError::repositoryFailure(QStringLiteral(
                                     "数据库产品更新影响行数异常"))});
      return;
    }

    // 校验审计日志写入
    const auto &auditResult = result.statementResults[1];
    if (auditResult.affectedRows != 1) {
      emit productUpdated(
          opRequestId,
          ProductOperationResult{false, std::nullopt,
                                 AppError::repositoryFailure(QStringLiteral(
                                     "更新产品审计日志写入异常"))});
      return;
    }

    // 通过查找ID,读取更新后的产品信息
    submitFindById(product.id, opRequestId, FindByIdPurpose::Updated);
  };
  // 提交任务与信号发射器到Router
  router_.submit(task, this, std::move(emitter));
}

// 设置产品状态
void MySqlProductRepository::setProductActive(quint32 id, bool active,
                                              const AuditContext &auditContext,
                                              QUuid opRequestId) {
  if (id == 0) {
    emit productActiveSet(opRequestId, AppError{AppErrorCategory::Validation,
                                                AppErrorCode::InvalidProduct,
                                                QStringLiteral("产品id无效")});
    return;
  }
  // 创建更新语句
  DatabaseStatement statement;
  statement.type = StatementType::Command;
  statement.sql = QStringLiteral(
      "UPDATE products SET is_active = :is_active WHERE id = :id");
  statement.parameters.insert("id", id);
  statement.parameters.insert("is_active", active);

  // 审计日志写入语句
  DatabaseStatement statementAudit;
  statementAudit.type = StatementType::Command;
  statementAudit.sql =
      QStringLiteral("INSERT INTO audit_logs "
                     "(operator_id, username, action, target_type, target_id, "
                     "detail, created_at) "
                     "SELECT :operatorId, u.username, 'set_active', 'product', "
                     "CAST(:targetId AS CHAR), "
                     "JSON_OBJECT('module', 'product', 'active', :active, "
                     "'action', 'set_active'), "
                     "CURRENT_TIMESTAMP(3) "
                     "FROM users u "
                     "WHERE u.id = :operatorId");
  statementAudit.parameters.insert("operatorId", auditContext.operatorId);
  statementAudit.parameters.insert("targetId", id);
  statementAudit.parameters.insert("active", active);

  // 包装事务型任务
  DatabaseTask task;
  task.requestId = QUuid::createUuid();
  task.type = DatabaseTaskType::Transaction;
  task.statements.append(statement);
  task.statements.append(statementAudit);
  // 构造信号发射器,处理任务结果
  SignalEmitter emitter = [this, opRequestId,
                           id](const DatabaseResult &result) {
    if (!result.isSucceeded()) {
      log_.error(QStringLiteral("setProductActive 数据库任务失败: %1 %2")
                     .arg(result.error.message, result.error.databaseText));
      emit productActiveSet(opRequestId,
                            mapDatabaseErrorToAppError(result.error));
      return;
    }

    if (result.statementResults.size() != 2) {
      emit productActiveSet(
          opRequestId, AppError::repositoryFailure(
                           QStringLiteral("设置产品状态事务结果数量异常")));
      return;
    }

    // 校验产品状态更新
    const auto &updateResult = result.statementResults[0];
    if (updateResult.affectedRows > 1) {
      emit productActiveSet(
          opRequestId, AppError::repositoryFailure(
                           QStringLiteral("数据库产品状态更新影响行数异常")));
      return;
    }

    // 校验审计日志写入
    const auto &auditResult = result.statementResults[1];
    if (auditResult.affectedRows != 1) {
      emit productActiveSet(
          opRequestId, AppError::repositoryFailure(
                           QStringLiteral("设置产品状态审计日志写入异常")));
      return;
    }

    // 通过查找ID,确认产品存在并发出设置成功结果
    submitFindById(id, opRequestId, FindByIdPurpose::ActiveSet);
  };
  // 提交任务与信号发射器到Router
  router_.submit(task, this, std::move(emitter));
}
// 映射数据库错误到应用错误
AppError
MySqlProductRepository::mapDatabaseErrorToAppError(const DatabaseError &error) {
  switch (error.code) {
  case DatabaseErrorCode::QueueFull:
    return AppError::repositoryFailure(
        QStringLiteral("数据库任务队列已满,请稍后重试"));
  case DatabaseErrorCode::InvalidTask:
    return AppError::repositoryFailure(QStringLiteral("任务无效"));
  case DatabaseErrorCode::ShuttingDown:
    return AppError{AppErrorCategory::System, AppErrorCode::UnknownError,
                    QStringLiteral("系统正在关闭,请稍后重试")};
  case DatabaseErrorCode::PrepareFailed:
  case DatabaseErrorCode::ExecuteFailed:
  case DatabaseErrorCode::TransactionFailed:
    return AppError::databaseFailure(QStringLiteral("数据库操作失败"));
  case DatabaseErrorCode::Cancelled:
    return AppError::databaseFailure(QStringLiteral("操作已取消"));
  case DatabaseErrorCode::ConnectionFailed:
    return AppError::databaseFailure(QStringLiteral("数据库连接失败"));
  case DatabaseErrorCode::ResultTooLarge:
    return AppError::databaseFailure(QStringLiteral("查询结果集过大"));
  default:
    return AppError{AppErrorCategory::Database, AppErrorCode::UnknownError,
                    QStringLiteral("数据库错误")};
  }
}
// 将查找产品的数据库结果映射为操作结果
ProductOperationResult
MySqlProductRepository::mapFindResult(const DatabaseResult &result,
                                      const QString &operation) const {
  // 如果查询失败
  if (!result.isSucceeded()) {
    log_.error(
        QStringLiteral("%1 数据库任务失败: %2 %3")
            .arg(operation, result.error.message, result.error.databaseText));
    return ProductOperationResult{false, std::nullopt,
                                  mapDatabaseErrorToAppError(result.error)};
  }
  // 获取查询结果
  if (result.statementResults.isEmpty()) {
    return ProductOperationResult{
        false, std::nullopt,
        AppError::repositoryFailure(QStringLiteral("数据库结果为空"))};
  }
  const auto &statementResult = result.statementResults.constFirst();
  // 如果没有找到结果
  if (statementResult.rows.isEmpty()) {
    return ProductOperationResult{true, std::nullopt, std::nullopt};
  }
  // 将结果映射到Product对象
  const auto &row = statementResult.rows.constFirst();
  auto product = mapProductRow(statementResult.columns, row);
  // 如果映射失败
  if (!product.has_value()) {
    return ProductOperationResult{
        false, std::nullopt,
        AppError::repositoryFailure(QStringLiteral("产品映射失败"))};
  }
  // 映射成功
  return ProductOperationResult{true, product.value(), std::nullopt};
}
// 映射产品行到产品
std::optional<Product>
MySqlProductRepository::mapProductRow(const QStringList &columns,
                                      const QVariantList &row) {
  Product product;
  if (columns.size() != row.size()) {
    return std::nullopt;
  }
  for (int i = 0; i < columns.size(); ++i) {
    if (columns[i] == "id") {
      product.id = row[i].toUInt();
    } else if (columns[i] == "code") {
      product.code = row[i].toString();
    } else if (columns[i] == "name") {
      product.name = row[i].toString();
    } else if (columns[i] == "category_id") {
      product.categoryId = row[i].toUInt();
    } else if (columns[i] == "unit_id") {
      product.unitId = row[i].toUInt();
    } else if (columns[i] == "specification") {
      product.specification = row[i].toString();
    } else if (columns[i] == "active") {
      product.active = row[i].toBool();
    } else if (columns[i] == "safety_stock") {
      product.safetyStock = row[i].toInt();
    }
  }
  if (product.code.trimmed().isEmpty() || product.id == 0 ||
      product.name.trimmed().isEmpty() || product.categoryId == 0 ||
      product.unitId == 0 || product.safetyStock < 0) {
    return std::nullopt;
  }
  return product;
}
