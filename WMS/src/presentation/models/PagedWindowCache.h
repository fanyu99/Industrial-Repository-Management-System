// 分页滑动窗口缓存
// 将展示层的页面映射为对齐的数据块(默认 4 页)
#pragma once
#include "PageDto.h"
#include <QVector>
#include <QtGlobal>

template <typename T> class PagedWindowCache {
public:
  static constexpr int DefaultWindowPages = 4;

  // 根据目标逻辑页和单页大小创建查讯请求
  [[nodiscard]] static PageRequest
  makeBlockRequest(int targetPage, int displayPageSize = PAGESIZE,
                   int windowPages = DefaultWindowPages) noexcept {
    const int safePage = qMax(1, targetPage);
    const int safePageSize = displayPageSize > 0 ? displayPageSize : PAGESIZE;
    const int safeWindowPages = qMax(1, windowPages);
    const int blockPage = (safePage - 1) / safeWindowPages + 1;
    return PageRequest{blockPage, safePageSize * safeWindowPages};
  }

  // 写入整块窗口查询结果,然后设置目标页面
  void setWindow(const PageResult<T> &windowPage, int targetPage,
                 int displayPageSize = PAGESIZE) {
    const int safePageSize = displayPageSize > 0 ? displayPageSize : PAGESIZE;
    const int blockPage = windowPage.page > 0 ? windowPage.page : 1;
    const int blockSize =
        windowPage.pageSize > 0 ? windowPage.pageSize : safePageSize;
    const int pagesInWindow = qMax(1, blockSize / safePageSize);
    const int offset = (blockPage - 1) * blockSize;

    items_ = windowPage.items;
    total_ = qMax(0, windowPage.total);
    displayPageSize_ = safePageSize;
    windowStartPage_ = offset / safePageSize + 1;
    windowEndPage_ = windowStartPage_ + pagesInWindow - 1;
    currentPage_ = qMax(1, targetPage);
    valid_ = true;
  }

  void setSinglePage(const PageResult<T> &page) {
    const int safePageSize = page.pageSize > 0 ? page.pageSize : PAGESIZE;
    const int safePage = page.page > 0 ? page.page : 1;

    items_ = page.items;
    total_ = qMax(0, page.total);
    displayPageSize_ = safePageSize;
    windowStartPage_ = safePage;
    windowEndPage_ = safePage;
    currentPage_ = safePage;
    valid_ = true;
  }

  // 目标逻辑页是否命中当前有效窗口
  [[nodiscard]] bool canSwitchTo(int targetPage) const noexcept {
    if (!valid_ || targetPage < windowStartPage_ ||
        targetPage > windowEndPage_) {
      return false;
    }
    const int pages = totalPages();
    if (pages == 0) {
      return targetPage == 1;
    }
    return targetPage <= pages;
  }

  // 窗口内切换当前逻辑页(命中返回 true)
  bool switchToPage(int targetPage) noexcept {
    if (!canSwitchTo(targetPage)) {
      return false;
    }
    currentPage_ = targetPage;
    return true;
  }

  // 标记缓存失效(保留当前展示数据直至新数据到达)
  void invalidate() noexcept { valid_ = false; }

  // 彻底清空缓存与展示数据
  void clear() {
    items_.clear();
    total_ = 0;
    displayPageSize_ = PAGESIZE;
    windowStartPage_ = 1;
    windowEndPage_ = 0;
    currentPage_ = 1;
    valid_ = false;
  }

  // 当前逻辑页可见行数
  [[nodiscard]] int currentRowCount() const noexcept {
    const int start = currentSliceStart();
    if (start < 0 || start >= items_.size()) {
      return 0;
    }
    const int remaining = static_cast<int>(items_.size()) - start;
    return qMin(displayPageSize_, remaining);
  }

  // 读取当前逻辑页指定行数据(越界返回 nullptr)
  [[nodiscard]] const T *itemPtrAt(int row) const noexcept {
    if (row < 0 || row >= currentRowCount()) {
      return nullptr;
    }
    return &items_[currentSliceStart() + row];
  }

  [[nodiscard]] T itemAt(int row) const {
    if (const T *ptr = itemPtrAt(row)) {
      return *ptr;
    }
    return {};
  }

  [[nodiscard]] int total() const noexcept { return total_; }
  [[nodiscard]] int page() const noexcept { return currentPage_; }
  [[nodiscard]] int pageSize() const noexcept { return displayPageSize_; }
  [[nodiscard]] int totalPages() const noexcept {
    if (displayPageSize_ <= 0 || total_ <= 0) {
      return 0;
    }
    return (total_ + displayPageSize_ - 1) / displayPageSize_;
  }

private:
  [[nodiscard]] int currentSliceStart() const noexcept {
    if (currentPage_ < windowStartPage_) {
      return -1;
    }
    return (currentPage_ - windowStartPage_) * displayPageSize_;
  }

  QVector<T> items_; // 缓存页面数据
  int total_{0};
  int displayPageSize_{PAGESIZE};
  int windowStartPage_{1};
  int windowEndPage_{0};
  int currentPage_{1};
  bool valid_{false};
};
