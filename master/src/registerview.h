#ifndef REGISTERVIEW_H
#define REGISTERVIEW_H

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
class QPushButton;
class RegisterView;
class RegisterData;
class IModbusController;

class TypeDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    TypeDelegate(int area, RegisterView *owner, QObject *parent = nullptr);

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;

private:
    int           m_area;
    RegisterView *m_owner;
};

class ByteOrderDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    ByteOrderDelegate(int area, RegisterView *owner, QObject *parent = nullptr);

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;

private:
    int           m_area;
    RegisterView *m_owner;
};

struct RowData
{
    QString   name;
    int       plcAddr;
    int       protoAddr;
    DataType  type;
    ByteOrder byteOrder;

};

class RegisterView : public QWidget
{
    Q_OBJECT
public:
    explicit RegisterView(QWidget *parent = nullptr);

    void commitType(int area, int row, DataType tp);

    void commitByteOrder(int area, int row, ByteOrder bo);

    DataType rowType(int area, int row) const;

    void setRegisterData(RegisterData *data);

    void setController(IModbusController *controller);

public slots:
    void onReadResult(const ReadPoint &pt);
    void onWriteResult(int areaIndex, int protoAddr, bool ok, const QString &msg);

private slots:
    void onNameChanged(QTableWidgetItem *item);
    void onItemDoubleClicked(QTableWidgetItem *item);
    void onFlashTimeout();

private:
    void flashCell(QTableWidgetItem *item);
    void setupTab(int areaIndex);
    int  addRegisters(int areaIndex, int startAddr, int count,
                      DataType type, ByteOrder byteOrder);
    void fillRow(QTableWidget *t, int areaIndex, int r,
                 const RowData &rd, const AreaInfo &info);
    void rebuildPlan(int areaIndex);
    int  areaOf(QTableWidget *table) const;
    int  findRow(QTableWidget *table, int protoAddr) const;
    void onAddPointsInArea(int area);
    void onDeleteRowsInArea(int area, QTableWidget *t);
    void onClearArea(int area, QTableWidget *t);
    void onImportPoints();
    void onExportPoints();
    int  addImportedRows(int area, const QList<RowData> &rows);
    void setRowsType(int area, const QList<int> &rows, DataType type);
    void setRowsByteOrder(int area, const QList<int> &rows, ByteOrder bo);
    void showAreaMenu(QTableWidget *t, int area, const QPoint &pos);
    void doWrite(int area, QTableWidget *t, QPushButton *btn);
    QString addrText(int protoAddr) const;
    void setAddrHex(bool hex);
    QString valueText(DataType type, qint64 value) const;
    void setValueHex(bool hex);

    enum Col { ColName = 0, ColAddr, ColFunc, ColType, ColByteOrder, ColRaw,
               ColSet, ColWrite, ColStatus
             };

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
    RegisterData      *m_data = nullptr;
    IModbusController *m_controller = nullptr;
    QList<FlashEntry>  m_flashes;
    QTimer             m_flashTimer;
};

#endif
