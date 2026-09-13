// 产品DTO
#pragma once
#include <QString>
#include <optional>

// 产品传输DTO,偏传输,轻量
struct ProductListItemDto {
    quint32 id { 0 };
    QString code;
    QString name;

    quint32 categoryId { 0 };
    QString categoryName;

    quint32 unitId { 0 };
    QString unitName;
    
    QString specification;
    int safetyStock { 0 };
    bool active { false };
};

// 过滤器
struct ProductFilter {
    QString keyword;
    std::optional<quint32> categoryId;
    std::optional<bool> active;
};
// 产品选项DTO(供其他模块进行选择)
struct ProductOptionDto {
    quint32 id { 0 };
    QString code;
    QString name;
};
