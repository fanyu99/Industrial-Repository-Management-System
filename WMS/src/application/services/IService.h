#pragma once
#include "AppError.h"
#include "AuthenticatedUser.h"
#include "Permission.h"
#include <memory>
#include <optional>
// Service抽象接口:
class IService {
public:
  virtual ~IService() = default;
  // 是否登录
  [[nodiscard]] virtual bool isAuthenticated() const = 0;
  // 返回当前的用户
  [[nodiscard]] virtual std::optional<AuthenticatedUser>
  currentUser() const = 0;
  // 是否有权限
  [[nodiscard]] virtual bool hasPermission(Permission permission) const = 0;
  // 校验权限并返回错误
  [[nodiscard]] virtual std::optional<AppError>
  authorize(Permission permission) const = 0;
  // 清理当前的用户
  virtual void clearCurrentUser() = 0;
};
using ServicePtr = std::unique_ptr<IService>;
// Service种类
enum class ServiceType {
  Auth,
  Audit,
  Inbound,
  Outbound,
  Product,
  MasterData,
  Inventory,
  Count
};
constexpr inline int ServiceCount = static_cast<int>(ServiceType::Count);
inline int getTypeIndex(ServiceType type) { return static_cast<int>(type); }
