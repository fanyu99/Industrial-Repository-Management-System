// 分页DTO(通用分页模型)
#pragma once
#include <QVector>

// 默认每页条数
constexpr int PAGESIZE = 20;
// 分页请求
struct PageRequest {
    int page { 1 };
    int pageSize { PAGESIZE };
};
// 获取分页结果
template <typename T>
struct PageResult {
    QVector<T> items;
    int total { 0 };
    int page { 1 };
    int pageSize { PAGESIZE };

    // 总页数(向上取整)
    int totalPages() const noexcept { return (total + pageSize - 1) / pageSize; }
};
