#include "SessionManager.h"
SessionManager::SessionManager(QObject* parent)
    : QObject(parent)
{
}
// 设置当前用户
void SessionManager::setCurrentUser(const AuthenticatedUser& user)
{
    const bool wasAuthenticated = isAuthenticated();
    currentUser_ = user;

    if (wasAuthenticated != isAuthenticated()) {
        emit sessionChanged();
    }
}

void SessionManager::clearCurrentUser()
{
    if (!isAuthenticated())
        return;

    currentUser_.reset();
    emit sessionChanged();
    emit sessionEnded();
}

// 获取当前认证的用户(无/未认证则返回空optional)
std::optional<AuthenticatedUser> SessionManager::currentUser() const
{
    return currentUser_;
}

// 是否认证
bool SessionManager::isAuthenticated() const noexcept
{
    return currentUser_.has_value() && currentUser_->isValid();
}

// 是否有指定权限
bool SessionManager::hasPermission(Permission permission) const noexcept
{
    if (!isAuthenticated()) {
        return false;
    }
    return roleHasPermission(currentUser_.value().role, permission);
}

// 开启会话
void SessionManager::startSession(const AuthenticatedUser& user)
{
    if (!user.isValid()) {
        log_.warning(QStringLiteral("startSession 失败: 用户信息无效"));
        return;
    }

    const bool hadUser = isAuthenticated();
    currentUser_ = user;

    if (!hadUser) {
        log_.info(QStringLiteral("会话开始: userId=%1 userName=%2")
                      .arg(user.id)
                      .arg(user.userName));
        emit sessionStarted(user);
        emit sessionChanged();
    }
}

// 关闭会话
void SessionManager::endSession()
{
    if (!isAuthenticated())
        return;

    const auto user = currentUser_;
    currentUser_.reset();
    if (user.has_value()) {
        log_.info(QStringLiteral("会话结束: userId=%1 userName=%2")
                      .arg(user->id)
                      .arg(user->userName));
    }
    emit sessionChanged();
    emit sessionEnded();
}
