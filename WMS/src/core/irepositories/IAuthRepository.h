// 认证仓库接口 IAuthRepository 取出认证相关数据
//  告诉认证数据应当怎么被拿到
// 根据用户名查出认证凭证记录,或告诉调用方查询失败
#pragma once
#include "AppError.h"
#include "AuthCredentialRecord.h"
#include "AuthenticatedUser.h"
#include "LoginDto.h"
#include <QObject>
#include <QString>
#include <QUuid>
#include <optional>
struct FindCredentialResult {
    bool success { false };
    std::optional<AuthCredentialRecord> credential;
    std::optional<AppError> error;
};
// 认证仓库
class IAuthRepository : public QObject {
    Q_OBJECT
public:
    explicit IAuthRepository(QObject* parent = nullptr)
        : QObject(parent) {
    }
    ~IAuthRepository() override = default;
    // 根据用户名查询认证凭证(结果通过credentialFound信号反馈)
    virtual void findCredentialByUserName(const QString& userName,
        QUuid opRequestId)
        = 0;
    // 根据用户ID查询认证凭证(结果通过credentialFound信号反馈)
    virtual void findCredentialByUserId(quint32 userId,
        QUuid opRequestId)
        = 0;

signals:
    // 认证凭证查询结果
    void credentialFound(QUuid opRequestId, const FindCredentialResult& result);
};
