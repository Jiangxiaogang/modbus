#ifndef SLAVEVIEW_H
#define SLAVEVIEW_H

#include "registerpoint.h"
#include <QWidget>
#include <QList>
#include <QTimer>
#include <QPersistentModelIndex>
#include <QStyledItemDelegate>

class QTabWidget;
class QTableWidget;
class QTableWidgetItem;
class QStyleOptionViewItem;
class QModelIndex;
class SlaveView;
class SlaveData;

class TypeDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    TypeDelegate(int area, SlaveView *owner, QObject *parent = nullptr);

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;

private:
    int        m_area;
    SlaveView *m_owner;
};

class ByteOrderDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    ByteOrderDelegate(int area, SlaveView *owner, QObject *parent = nullptr);

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;

private:
    int        m_area;
    SlaveView *m_owner;
};

struct RowData
{
    QString   name;
    int       plcAddr;
    int       protoAddr;
    DataType  type;
    ByteOrder byteOrder;
};

// 从站寄存器数据视图：4 个区的点位表格，当前值列可直接编辑以设定模拟数据。
class SlaveView : public QWidget
{
    Q_OBJECT
public:
    explicit SlaveView(QWidget *parent = nullptr);

    void commitType(int area, int row, DataType tp);
    void commitByteOrder(int area, int row, ByteOrder bo);
    DataType rowType(int area, int row) const;

    void setSlaveData(SlaveData *data);

public slots:
    void onPointChanged(int area, int addr);

private slots:
    void onItemChanged(QTableWidgetItem *item);
    void onFlashTimeout();

private:
    void flashCell(QTableWidgetItem *item);
    void setupTab(int areaIndex);
    int  addRegisters(int areaIndex, int startAddr, int count,
                      DataType type, ByteOrder byteOrder);
    void fillRow(QTableWidget *t, int areaIndex, int r, const RowData &rd);
    int  areaOf(QTableWidget *table) const;
    int  findRow(QTableWidget *table, int protoAddr) const;
    void onAddPointsInArea(int area);
    void onDeleteRowsInArea(int area, QTableWidget *t);
    void onClearArea(int area, QTableWidget *t);
    void onImportPoints();
    void onExportPoints();
    int  addImportedRows(int area, const QList<RowData> &rows);
    void showAreaMenu(QTableWidget *t, int area, const QPoint &pos);
    void commitValue(int area, int row);
    void refreshRow(int area, int row, bool notify = true);
    void refreshAll();
    QString addrText(int protoAddr) const;
    void setAddrHex(bool hex);
    QString valueText(DataType type, qint64 value) const;
    void setValueHex(bool hex);

    enum Col { ColName = 0, ColAddr, ColFunc, ColType, ColByteOrder, ColValue };

    struct FlashEntry
    {
        QTableWidget        *table;
        QPersistentModelIndex index;
        qint64                startMs;
    };

    QTabWidget        *m_tabs;
    QTableWidget      *m_tables[4];
    QList<RowData>     m_rows[4];
    bool               m_hexAddr;
    bool               m_hexValue;
    SlaveData         *m_data = nullptr;
    QList<FlashEntry>  m_flashes;
    QTimer             m_flashTimer;
};

#endif
