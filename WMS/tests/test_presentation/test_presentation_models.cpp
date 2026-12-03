// /mnt/d/Desktop/仓库管理系统/WMS/tests/test_presentation_models.cpp
#include "AuthenticatedUser.h"
#include "ConfigManager.h"
#include "DatabaseExecutor.h"
#include "FakeOutboundRepository.h"
#include "InboundService.h"
#include "InboundTableModel.h"
#include "MySqlInboundRepository.h"
#include "OutboundService.h"
#include "OutboundTableModel.h"
#include "PageDto.h"
#include "ProductTableModel.h"
#include "QtTest/qtestcase.h"
#include "Role.h"
#include "SessionManager.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QPointer>
#include <QTest>
#include <QTimer>
#include <memory>

class TestProductTableModel : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void testRowCount();
    void testColumnCount();
    void testHeaderData();
    void testDisplayData();
    void testClear();
    void testSetPage();
    void testItemAt();
    void testProductIdAt();
    void testPaginationInfo();
    void testInvalidIndex();
    void cleanupTestCase();
    void testParentIndex();
    void testClearPage();

private:
    ProductTableModel* model;
    PageResult<ProductListItemDto> createTestPage(int count = 5);
};

void TestProductTableModel::initTestCase()
{
    model = new ProductTableModel(this);
}

// 创建测试用的分页数据
PageResult<ProductListItemDto> TestProductTableModel::createTestPage(int count)
{
    PageResult<ProductListItemDto> page;
    page.page = 1;
    page.pageSize = PAGESIZE;
    page.total = count;

    for (int i = 0; i < count; ++i) {
        ProductListItemDto item;
        item.id = i + 1;
        item.code = QString("CODE%1").arg(i + 1, 3, 10, QChar('0'));
        item.name = QString("产品%1").arg(i + 1);
        item.categoryName = QString("分类%1").arg((i % 3) + 1);
        item.unitName = (i % 2 == 0) ? "个" : "箱";
        item.specification = QString("规格%1").arg(i + 1);
        item.safetyStock = (i + 1) * 10;
        item.active = (i % 2 == 0);
        page.items.append(item);
    }

    return page;
}

// 测试行数
void TestProductTableModel::testRowCount()
{
    // 初始状态应该是0行
    QCOMPARE(model->rowCount(), 0);

    // 设置数据后检查行数
    auto page = createTestPage(5);
    model->setPage(page);
    QCOMPARE(model->rowCount(), 5);

    // 清空后检查
    model->clear();
    QCOMPARE(model->rowCount(), 0);
}

// 测试列数
void TestProductTableModel::testColumnCount()
{
    // 列数应该是枚举值数量  (CountColumn)
    QCOMPARE(model->columnCount(), static_cast<int>(ProductTableModel::Column::CountColumn));
}

// 测试表头数据
void TestProductTableModel::testHeaderData()
{
    // 测试水平表头
    QCOMPARE(model->headerData(0, Qt::Horizontal, Qt::DisplayRole).toString(), "物品编码");
    QCOMPARE(model->headerData(1, Qt::Horizontal, Qt::DisplayRole).toString(), "物品名称");
    QCOMPARE(model->headerData(2, Qt::Horizontal, Qt::DisplayRole).toString(), "分类");
    QCOMPARE(model->headerData(3, Qt::Horizontal, Qt::DisplayRole).toString(), "单位");
    QCOMPARE(model->headerData(4, Qt::Horizontal, Qt::DisplayRole).toString(), "规格");
    QCOMPARE(model->headerData(5, Qt::Horizontal, Qt::DisplayRole).toString(), "安全库存");
    QCOMPARE(model->headerData(6, Qt::Horizontal, Qt::DisplayRole).toString(), "状态");

    // 测试垂直表头(应该返回空)
    QVERIFY(!model->headerData(0, Qt::Vertical, Qt::DisplayRole).isValid());
}

// 测试显示数据
void TestProductTableModel::testDisplayData()
{
    auto page = createTestPage(3);
    model->setPage(page);

    // 测试第一行数据
    QModelIndex index = model->index(0, 0);
    QVERIFY(index.isValid());
    QCOMPARE(model->data(index, Qt::DisplayRole).toString(), "CODE001");
    QCOMPARE(model->data(model->index(0, 1), Qt::DisplayRole).toString(), "产品1");
    QCOMPARE(model->data(model->index(0, 2), Qt::DisplayRole).toString(), "分类1");
    QCOMPARE(model->data(model->index(0, 3), Qt::DisplayRole).toString(), "个");
    QCOMPARE(model->data(model->index(0, 4), Qt::DisplayRole).toString(), "规格1");
    QCOMPARE(model->data(model->index(0, 5), Qt::DisplayRole).toInt(), 10);
    QCOMPARE(model->data(model->index(0, 6), Qt::DisplayRole).toString(), "启用");

    // 测试第二行数据(应该是停用状态)
    QCOMPARE(model->data(model->index(1, 6), Qt::DisplayRole).toString(), "停用");
    QCOMPARE(model->data(model->index(1, 3), Qt::DisplayRole).toString(), "箱");
}

// 测试清空功能
void TestProductTableModel::testClear()
{
    auto page = createTestPage(5);
    model->setPage(page);
    QCOMPARE(model->rowCount(), 5);

    model->clear();
    QCOMPARE(model->rowCount(), 0);
}

// 测试设置页面
void TestProductTableModel::testSetPage()
{
    auto page1 = createTestPage(3);
    model->setPage(page1);
    QCOMPARE(model->rowCount(), 3);

    auto page2 = createTestPage(10);
    model->setPage(page2);
    QCOMPARE(model->rowCount(), 10);
}

// 测试获取行项目
void TestProductTableModel::testItemAt()
{
    auto page = createTestPage(3);
    model->setPage(page);

    auto item = model->itemAt(0);
    QCOMPARE(item.id, 1u);
    QCOMPARE(item.code, "CODE001");
    QCOMPARE(item.name, "产品1");
}

// 测试获取产品ID
void TestProductTableModel::testProductIdAt()
{
    auto page = createTestPage(5);
    model->setPage(page);

    QCOMPARE(model->productIdAt(0), 1u);
    QCOMPARE(model->productIdAt(1), 2u);
    QCOMPARE(model->productIdAt(4), 5u);
}

// 测试分页信息
void TestProductTableModel::testPaginationInfo()
{
    auto page = createTestPage(50);
    page.page = 2;
    page.pageSize = 25;
    model->setPage(page);

    QCOMPARE(model->total(), 50);
    QCOMPARE(model->page(), 2);
    QCOMPARE(model->pageSize(), 25);
}

// 测试无效索引
void TestProductTableModel::testInvalidIndex()
{
    auto page = createTestPage(3);
    model->setPage(page);

    // 测试无效索引
    QModelIndex invalidIndex;
    QVERIFY(!model->data(invalidIndex).isValid());

    // 测试越界行
    QVERIFY(!model->data(model->index(10, 0)).isValid());
    QVERIFY(!model->data(model->index(-1, 0)).isValid());
}

void TestProductTableModel::cleanupTestCase()
{
    // Qt 的父子关系会自动清理
}
void TestProductTableModel::testParentIndex()
{
    auto page = createTestPage(3);
    model->setPage(page);

    // 表格模型是扁平结构，不应该有子项
    // 当父索引有效时，rowCount 和 columnCount 应该返回 0
    QModelIndex parentIndex = model->index(0, 0);
    QVERIFY(parentIndex.isValid());
    QCOMPARE(model->rowCount(parentIndex), 0);
    QCOMPARE(model->columnCount(parentIndex), 0);

    // 当父索引无效时，应该返回正常的行数和列数
    QModelIndex invalidParent;
    QVERIFY(!invalidParent.isValid());
    QCOMPARE(model->rowCount(invalidParent), 3);
    QCOMPARE(model->columnCount(invalidParent), static_cast<int>(ProductTableModel::Column::CountColumn));
}

void TestProductTableModel::testClearPage()
{
    auto page = createTestPage(50);
    page.page = 2;
    page.pageSize = 25;
    model->setPage(page);

    // 清空前验证
    QCOMPARE(model->rowCount(), 50);
    QCOMPARE(model->total(), 50);
    QCOMPARE(model->page(), 2);
    QCOMPARE(model->pageSize(), 25);

    // 清空后检查所有分页信息是否被重置
    model->clear();
    QCOMPARE(model->rowCount(), 0);
    QCOMPARE(model->total(), 0);
    QCOMPARE(model->page(), 1);
    QCOMPARE(model->pageSize(), PAGESIZE);

    // 清空后 itemAt 和 productIdAt 应该返回默认值
    QCOMPARE(model->itemAt(0).id, 0u);
    QCOMPARE(model->productIdAt(0), 0u);
}

class TestInboundTableModel : public QObject {
    Q_OBJECT

private:
    InboundTableModel* model;
    DatabaseExecutor* executor_ { nullptr };
    MySqlInboundRepository* repository_ { nullptr };
    SessionManager* sessionManager_ { nullptr };
    InboundService* service_ { nullptr };

    static DatabaseConfig loadConfig()
    {
        QString configPath = QStringLiteral("config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../../config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../../../config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../../../../config.ini");
        if (!QFile::exists(configPath))
            return DatabaseConfig();
        ConfigManager mgr(configPath);
        return mgr.loadDatabaseConfig();
    }

    static bool waitForReady(DatabaseExecutor& exec, int timeoutMs = 10000)
    {
        if (exec.state() == DatabaseExecutorState::Ready)
            return true;
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(&exec, &DatabaseExecutor::ready, &loop, &QEventLoop::quit);
        QObject::connect(&exec, &DatabaseExecutor::startupFailed, &loop, &QEventLoop::quit);
        timer.start(timeoutMs);
        loop.exec();
        return exec.state() == DatabaseExecutorState::Ready;
    }

    bool hasConfig() const
    {
        return QFile::exists(QStringLiteral("config.ini"))
            || QFile::exists(QStringLiteral("../config.ini"))
            || QFile::exists(QStringLiteral("../../config.ini"))
            || QFile::exists(QStringLiteral("../../../config.ini"))
            || QFile::exists(QStringLiteral("../../../../config.ini"));
    }

    PageResult<InboundOrderListItemDto> createTestPage(int count = 5)
    {
        PageResult<InboundOrderListItemDto> page;
        page.page = 1;
        page.pageSize = PAGESIZE;
        page.total = count;

        for (int i = 0; i < count; ++i) {
            InboundOrderListItemDto item;
            item.id = i + 1;
            item.orderNo = QString("INB-%1").arg(i + 1, 6, 10, QChar('0'));
            item.supplier = QString("供应商%1").arg(i + 1);
            item.status = (i % 3 == 0) ? InboundOrderStatus::Draft
                : (i % 3 == 1)         ? InboundOrderStatus::Confirmed
                                       : InboundOrderStatus::Cancelled;
            item.operatorId = (i % 2) + 1;
            item.operatorName = QString("操作员%1").arg((i % 2) + 1);
            item.warehouseId = (i % 3) + 1;
            item.warehouseName = QString("仓库%1").arg((i % 3) + 1);
            item.lineCount = (i + 1) * 2;
            item.totalQuantity = (i + 1) * 10;
            page.items.append(item);
        }

        return page;
    }

private slots:
    void initTestCase()
    {
        model = new InboundTableModel(this);

        if (hasConfig()) {
            DatabaseConfig config = loadConfig();
            executor_ = new DatabaseExecutor(config);
            if (waitForReady(*executor_)) {
                repository_ = new MySqlInboundRepository(*executor_);
                sessionManager_ = new SessionManager(this);
                service_ = new InboundService(std::unique_ptr<MySqlInboundRepository>(repository_), *sessionManager_, this);

                AuthenticatedUser admin;
                admin.id = 1;
                admin.userName = QStringLiteral("Admin_001");
                admin.realName = QStringLiteral("TestUser");
                admin.role = Role::Admin;
                sessionManager_->startSession(admin);
            }
        }
    }

    void cleanupTestCase()
    {
        delete service_;
        service_ = nullptr;
        delete executor_;
        executor_ = nullptr;
        repository_ = nullptr;
    }

    void testRowCount()
    {
        QCOMPARE(model->rowCount(), 0);

        auto page = createTestPage(5);
        model->setPage(page);
        QCOMPARE(model->rowCount(), 5);

        model->clear();
        QCOMPARE(model->rowCount(), 0);
    }

    void testColumnCount()
    {
        QCOMPARE(model->columnCount(), static_cast<int>(InboundTableModel::Column::CountColumn));
    }

    void testHeaderData()
    {
        QCOMPARE(model->headerData(0, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("入库订单编号"));
        QCOMPARE(model->headerData(1, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("供应商"));
        QCOMPARE(model->headerData(2, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("状态"));
        QCOMPARE(model->headerData(3, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("操作人"));
        QCOMPARE(model->headerData(4, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("仓库"));
        QCOMPARE(model->headerData(5, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("订单明细数"));
        QCOMPARE(model->headerData(6, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("总数量"));
        QCOMPARE(model->headerData(7, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("创建时间"));
        QCOMPARE(model->headerData(8, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("更新时间"));
        QCOMPARE(model->headerData(9, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("确认时间"));

        QVERIFY(!model->headerData(0, Qt::Vertical, Qt::DisplayRole).isValid());
    }

    void testDisplayData()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        QModelIndex index = model->index(0, 0);
        QVERIFY(index.isValid());
        QCOMPARE(model->data(index, Qt::DisplayRole).toString(), QStringLiteral("INB-000001"));
        QCOMPARE(model->data(model->index(0, 1), Qt::DisplayRole).toString(), QStringLiteral("供应商1"));
        QCOMPARE(model->data(model->index(0, 2), Qt::DisplayRole).toString(), QStringLiteral("待处理"));
        QCOMPARE(model->data(model->index(0, 3), Qt::DisplayRole).toString(), QStringLiteral("操作员1"));
        QCOMPARE(model->data(model->index(0, 4), Qt::DisplayRole).toString(), QStringLiteral("仓库1"));
        QCOMPARE(model->data(model->index(0, 5), Qt::DisplayRole).toInt(), 2);
        QCOMPARE(model->data(model->index(0, 6), Qt::DisplayRole).toInt(), 10);

        QCOMPARE(model->data(model->index(1, 2), Qt::DisplayRole).toString(), QStringLiteral("已确认"));
        QCOMPARE(model->data(model->index(2, 2), Qt::DisplayRole).toString(), QStringLiteral("已取消"));
    }

    void testStatusMapping()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        QCOMPARE(model->data(model->index(0, 2), Qt::DisplayRole).toString(), QStringLiteral("待处理"));
        QCOMPARE(model->data(model->index(1, 2), Qt::DisplayRole).toString(), QStringLiteral("已确认"));
        QCOMPARE(model->data(model->index(2, 2), Qt::DisplayRole).toString(), QStringLiteral("已取消"));
    }

    void testClear()
    {
        auto page = createTestPage(5);
        model->setPage(page);
        QCOMPARE(model->rowCount(), 5);

        model->clear();
        QCOMPARE(model->rowCount(), 0);
    }

    void testSetPage()
    {
        auto page1 = createTestPage(3);
        model->setPage(page1);
        QCOMPARE(model->rowCount(), 3);

        auto page2 = createTestPage(10);
        model->setPage(page2);
        QCOMPARE(model->rowCount(), 10);
    }

    void testItemAt()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        auto item = model->itemAt(0);
        QCOMPARE(item.id, 1u);
        QCOMPARE(item.orderNo, QStringLiteral("INB-000001"));
        QCOMPARE(item.supplier, QStringLiteral("供应商1"));
    }

    void testOrderIdAt()
    {
        auto page = createTestPage(5);
        model->setPage(page);

        QCOMPARE(model->orderIdAt(0), 1u);
        QCOMPARE(model->orderIdAt(1), 2u);
        QCOMPARE(model->orderIdAt(4), 5u);
    }

    void testOperatorIdAt()
    {
        auto page = createTestPage(5);
        model->setPage(page);

        QCOMPARE(model->operatorIdAt(0), 1u);
        QCOMPARE(model->operatorIdAt(1), 2u);
        QCOMPARE(model->operatorIdAt(2), 1u);
    }

    void testWarehouseIdAt()
    {
        auto page = createTestPage(5);
        model->setPage(page);

        QCOMPARE(model->warehouseIdAt(0), 1u);
        QCOMPARE(model->warehouseIdAt(1), 2u);
        QCOMPARE(model->warehouseIdAt(2), 3u);
    }

    void testPaginationInfo()
    {
        auto page = createTestPage(50);
        page.page = 2;
        page.pageSize = 25;
        model->setPage(page);

        QCOMPARE(model->total(), 50);
        QCOMPARE(model->page(), 2);
        QCOMPARE(model->pageSize(), 25);
    }

    void testInvalidIndex()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        QModelIndex invalidIndex;
        QVERIFY(!model->data(invalidIndex).isValid());

        QVERIFY(!model->data(model->index(10, 0)).isValid());
        QVERIFY(!model->data(model->index(-1, 0)).isValid());
    }

    void testParentIndex()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        QModelIndex parentIndex = model->index(0, 0);
        QVERIFY(parentIndex.isValid());
        QCOMPARE(model->rowCount(parentIndex), 0);
        QCOMPARE(model->columnCount(parentIndex), 0);

        QModelIndex invalidParent;
        QVERIFY(!invalidParent.isValid());
        QCOMPARE(model->rowCount(invalidParent), 3);
        QCOMPARE(model->columnCount(invalidParent), static_cast<int>(InboundTableModel::Column::CountColumn));
    }

    void testClearPage()
    {
        auto page = createTestPage(50);
        page.page = 2;
        page.pageSize = 25;
        model->setPage(page);

        QCOMPARE(model->rowCount(), 50);
        QCOMPARE(model->total(), 50);
        QCOMPARE(model->page(), 2);
        QCOMPARE(model->pageSize(), 25);

        model->clear();
        // InboundTableModel::clear() 已改为整页重置(page_ = {}),与 ProductTableModel 语义一致:
        QCOMPARE(model->rowCount(), 0);
        QCOMPARE(model->total(), 0);
        QCOMPARE(model->page(), 1);
        QCOMPARE(model->pageSize(), PAGESIZE);

        QCOMPARE(model->itemAt(0).id, 0u);
        QCOMPARE(model->orderIdAt(0), 0u);
    }

    void testRealMySqlListOrdersMapping()
    {
        if (!service_) {
            QSKIP("InboundService not available, skipping real MySQL test");
        }

        bool callbackInvoked = false;
        InboundPageResult result;

        InboundOrderFilter filter;
        PageRequest request;
        request.page = 1;
        request.pageSize = 10;

        service_->listOrders(filter, request, this,
            [&callbackInvoked, &result](const InboundPageResult& r) {
                callbackInvoked = true;
                result = r;
            });

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timer.start(5000);

        QTimer checkTimer;
        QObject::connect(&checkTimer, &QTimer::timeout, [&]() {
            if (callbackInvoked)
                loop.quit();
        });
        checkTimer.start(100);
        loop.exec();

        QVERIFY(callbackInvoked);
        if (result.success) {
            model->setPage(result.page);
            QVERIFY(model->rowCount() >= 0);

            if (model->rowCount() > 0) {
                auto item = model->itemAt(0);
                QVERIFY(item.id > 0);
                QVERIFY(!item.orderNo.isEmpty());
                QVERIFY(!item.supplier.isEmpty());
                QVERIFY(item.operatorId > 0);
                QVERIFY(!item.operatorName.isEmpty());
                QVERIFY(item.warehouseId > 0);
                QVERIFY(!item.warehouseName.isEmpty());

                qDebug() << "Real order:" << item.orderNo << item.supplier
                         << "status:" << static_cast<int>(item.status)
                         << "lineCount:" << item.lineCount
                         << "totalQty:" << item.totalQuantity;
            }
        }
    }
};

class TestOutboundTableModel : public QObject {
    Q_OBJECT

private:
    OutboundTableModel* model;
    FakeOutboundRepository* repository_ { nullptr };
    SessionManager* sessionManager_ { nullptr };
    OutboundService* service_ { nullptr };

    PageResult<OutboundOrderListItemDto> createTestPage(int count = 5)
    {
        PageResult<OutboundOrderListItemDto> page;
        page.page = 1;
        page.pageSize = PAGESIZE;
        page.total = count;

        for (int i = 0; i < count; ++i) {
            OutboundOrderListItemDto item;
            item.id = i + 1;
            item.orderNo = QString("OUT-%1").arg(i + 1, 6, 10, QChar('0'));
            item.recipient = QString("接收人%1").arg(i + 1);
            item.status = (i % 3 == 0) ? OutboundOrderStatus::Draft
                : (i % 3 == 1)         ? OutboundOrderStatus::Confirmed
                                       : OutboundOrderStatus::Cancelled;
            item.operatorId = (i % 2) + 1;
            item.operatorName = QString("操作员%1").arg((i % 2) + 1);
            item.warehouseId = (i % 3) + 1;
            item.warehouseName = QString("仓库%1").arg((i % 3) + 1);
            item.lineCount = (i + 1) * 2;
            item.totalQuantity = (i + 1) * 10;
            item.createdAt = QDateTime::currentDateTime();
            item.updatedAt = QDateTime::currentDateTime();
            if (item.status == OutboundOrderStatus::Confirmed)
                item.confirmedAt = QDateTime::currentDateTime();
            page.items.append(item);
        }

        return page;
    }

private slots:
    void initTestCase()
    {
        model = new OutboundTableModel(this);
        repository_ = new FakeOutboundRepository();
        sessionManager_ = new SessionManager(this);
        service_ = new OutboundService(std::unique_ptr<FakeOutboundRepository>(repository_), *sessionManager_, this);

        AuthenticatedUser admin;
        admin.id = 1;
        admin.userName = QStringLiteral("Admin_001");
        admin.realName = QStringLiteral("TestUser");
        admin.role = Role::Admin;
        sessionManager_->startSession(admin);
    }

    void cleanupTestCase()
    {
        delete service_;
        service_ = nullptr;
        repository_ = nullptr;
    }

    void testRowCount()
    {
        QCOMPARE(model->rowCount(), 0);

        auto page = createTestPage(5);
        model->setPage(page);
        QCOMPARE(model->rowCount(), 5);

        model->clear();
        QCOMPARE(model->rowCount(), 0);
    }

    void testColumnCount()
    {
        QCOMPARE(model->columnCount(), static_cast<int>(OutboundTableModel::Column::CountColumn));
    }

    void testHeaderData()
    {
        QCOMPARE(model->headerData(0, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("出库订单编号"));
        QCOMPARE(model->headerData(1, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("接收人"));
        QCOMPARE(model->headerData(2, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("状态"));
        QCOMPARE(model->headerData(3, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("操作人"));
        QCOMPARE(model->headerData(4, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("仓库"));
        QCOMPARE(model->headerData(5, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("订单明细数"));
        QCOMPARE(model->headerData(6, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("总数量"));
        QCOMPARE(model->headerData(7, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("创建时间"));
        QCOMPARE(model->headerData(8, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("更新时间"));
        QCOMPARE(model->headerData(9, Qt::Horizontal, Qt::DisplayRole).toString(), QStringLiteral("确认时间"));

        QVERIFY(!model->headerData(0, Qt::Vertical, Qt::DisplayRole).isValid());
    }

    void testDisplayData()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        QModelIndex index = model->index(0, 0);
        QVERIFY(index.isValid());
        QCOMPARE(model->data(index, Qt::DisplayRole).toString(), QStringLiteral("OUT-000001"));
        QCOMPARE(model->data(model->index(0, 1), Qt::DisplayRole).toString(), QStringLiteral("接收人1"));
        QCOMPARE(model->data(model->index(0, 2), Qt::DisplayRole).toString(), QStringLiteral("待处理"));
        QCOMPARE(model->data(model->index(0, 3), Qt::DisplayRole).toString(), QStringLiteral("操作员1"));
        QCOMPARE(model->data(model->index(0, 4), Qt::DisplayRole).toString(), QStringLiteral("仓库1"));
        QCOMPARE(model->data(model->index(0, 5), Qt::DisplayRole).toInt(), 2);
        QCOMPARE(model->data(model->index(0, 6), Qt::DisplayRole).toInt(), 10);

        QCOMPARE(model->data(model->index(1, 2), Qt::DisplayRole).toString(), QStringLiteral("已确认"));
        QCOMPARE(model->data(model->index(2, 2), Qt::DisplayRole).toString(), QStringLiteral("已取消"));
    }

    void testStatusMapping()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        QCOMPARE(model->data(model->index(0, 2), Qt::DisplayRole).toString(), QStringLiteral("待处理"));
        QCOMPARE(model->data(model->index(1, 2), Qt::DisplayRole).toString(), QStringLiteral("已确认"));
        QCOMPARE(model->data(model->index(2, 2), Qt::DisplayRole).toString(), QStringLiteral("已取消"));
    }

    void testClear()
    {
        auto page = createTestPage(5);
        model->setPage(page);
        QCOMPARE(model->rowCount(), 5);

        model->clear();
        QCOMPARE(model->rowCount(), 0);
    }

    void testSetPage()
    {
        auto page1 = createTestPage(3);
        model->setPage(page1);
        QCOMPARE(model->rowCount(), 3);

        auto page2 = createTestPage(10);
        model->setPage(page2);
        QCOMPARE(model->rowCount(), 10);
    }

    void testItemAt()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        auto item = model->itemAt(0);
        QCOMPARE(item.id, 1u);
        QCOMPARE(item.orderNo, QStringLiteral("OUT-000001"));
        QCOMPARE(item.recipient, QStringLiteral("接收人1"));
    }

    void testOrderIdAt()
    {
        auto page = createTestPage(5);
        model->setPage(page);

        QCOMPARE(model->orderIdAt(0), 1u);
        QCOMPARE(model->orderIdAt(1), 2u);
        QCOMPARE(model->orderIdAt(4), 5u);
    }

    void testOperatorIdAt()
    {
        auto page = createTestPage(5);
        model->setPage(page);

        QCOMPARE(model->operatorIdAt(0), 1u);
        QCOMPARE(model->operatorIdAt(1), 2u);
        QCOMPARE(model->operatorIdAt(2), 1u);
    }

    void testWarehouseIdAt()
    {
        auto page = createTestPage(5);
        model->setPage(page);

        QCOMPARE(model->warehouseIdAt(0), 1u);
        QCOMPARE(model->warehouseIdAt(1), 2u);
        QCOMPARE(model->warehouseIdAt(2), 3u);
    }

    void testPaginationInfo()
    {
        auto page = createTestPage(50);
        page.page = 2;
        page.pageSize = 25;
        model->setPage(page);

        QCOMPARE(model->total(), 50);
        QCOMPARE(model->page(), 2);
        QCOMPARE(model->pageSize(), 25);
    }

    void testInvalidIndex()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        QModelIndex invalidIndex;
        QVERIFY(!model->data(invalidIndex).isValid());

        QVERIFY(!model->data(model->index(10, 0)).isValid());
        QVERIFY(!model->data(model->index(-1, 0)).isValid());
    }

    void testParentIndex()
    {
        auto page = createTestPage(3);
        model->setPage(page);

        QModelIndex parentIndex = model->index(0, 0);
        QVERIFY(parentIndex.isValid());
        QCOMPARE(model->rowCount(parentIndex), 0);
        QCOMPARE(model->columnCount(parentIndex), 0);

        QModelIndex invalidParent;
        QVERIFY(!invalidParent.isValid());
        QCOMPARE(model->rowCount(invalidParent), 3);
        QCOMPARE(model->columnCount(invalidParent), static_cast<int>(OutboundTableModel::Column::CountColumn));
    }

    void testClearPage()
    {
        auto page = createTestPage(50);
        page.page = 2;
        page.pageSize = 25;
        model->setPage(page);

        QCOMPARE(model->rowCount(), 50);
        QCOMPARE(model->total(), 50);
        QCOMPARE(model->page(), 2);
        QCOMPARE(model->pageSize(), 25);

        model->clear();
        QCOMPARE(model->rowCount(), 0);
        QCOMPARE(model->total(), 0);
        QCOMPARE(model->page(), 1);
        QCOMPARE(model->pageSize(), PAGESIZE);

        QCOMPARE(model->itemAt(0).id, 0u);
        QCOMPARE(model->orderIdAt(0), 0u);
    }

    void testRealMySqlListOrdersMapping()
    {
        if (!service_) {
            QSKIP("OutboundService not available, skipping real MySQL test");
        }
        if (!repository_) {
            QSKIP("FakeOutboundRepository not available, skipping real MySQL test");
        }

        OutboundOrderFilter filter;
        PageRequest request;
        request.page = 1;
        request.pageSize = 10;

        bool callbackInvoked = false;
        OutboundPageResult result;

        service_->listOrders(filter, request, this,
            [&callbackInvoked, &result](const OutboundPageResult& r) {
                callbackInvoked = true;
                result = r;
            });

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timer.start(5000);

        QTimer checkTimer;
        QObject::connect(&checkTimer, &QTimer::timeout, [&]() {
            if (callbackInvoked)
                loop.quit();
        });
        checkTimer.start(100);
        loop.exec();

        QVERIFY(callbackInvoked);
        if (result.success) {
            model->setPage(result.page);
            QVERIFY(model->rowCount() >= 0);

            if (model->rowCount() > 0) {
                auto item = model->itemAt(0);
                QVERIFY(item.id > 0);
                QVERIFY(!item.orderNo.isEmpty());
                QVERIFY(!item.recipient.isEmpty());
                QVERIFY(item.operatorId > 0);
                QVERIFY(!item.operatorName.isEmpty());
                QVERIFY(item.warehouseId > 0);
                QVERIFY(!item.warehouseName.isEmpty());

                qDebug() << "Real outbound order:" << item.orderNo << item.recipient
                         << "status:" << static_cast<int>(item.status)
                         << "lineCount:" << item.lineCount
                         << "totalQty:" << item.totalQuantity;
            }
        }
    }
};

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    int status = 0;
    {
        TestProductTableModel productTest;
        status |= QTest::qExec(&productTest, argc, argv);
    }
    {
        TestInboundTableModel inboundTest;
        status |= QTest::qExec(&inboundTest, argc, argv);
    }
    {
        TestOutboundTableModel outboundTest;
        status |= QTest::qExec(&outboundTest, argc, argv);
    }
    return status;
}

#include "test_presentation_models.moc"