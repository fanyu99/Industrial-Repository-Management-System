#pragma once
#include "AppError.h"
#include "AuthenticatedUser.h"
#include "DatabaseTypes.h"
#include "IAuthRepository.h"
#include "Logger.h"
#include "Router.h"
#include <QHash>
#include <QObject>
#include <QUuid>
class MySqlAuthRepository : public IAuthRepository {
    Q_OBJECT
public:
    explicit MySqlAuthRepository(Router& router);
    ~MySqlAuthRepository() override = default;
    // 通过用户名查询认证凭证记录
    void findCredentialByUserName(const QString& userName,
        QUuid opRequestId) override;
    // 通过用户ID查询认证凭证记录
    void findCredentialByUserId(quint32 userId,
        QUuid opRequestId) override;
    // 将数据库错误映射为应用错误
    AppError mapDatabaseErrorToAppError(DatabaseError error) const;
    // 将数据库结果映射为认证凭证记录
    std::optional<AuthCredentialRecord> mapStatementResultToFindCredentialResult(const QStringList& columns, const QVariantList& row) const;

private:
    // 提交凭证查询任务,结果发出credentialFound
    void submitFindCredential(const DatabaseStatement& statement, QUuid opRequestId);
    Router& router_;
    LogContext log_ { Logger::instance(), QStringLiteral("MySqlAuthRepository") }; // 日志上下文
};