#include "slaveview.h"
#include "slavedata.h"
#include "addregisterdialog.h"
#include "registerpoint.h"

#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QComboBox>
#include <QMenu>
#include <QActionGroup>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QSet>
#include <algorithm>
#include <cstring>

static QTableWidgetItem *makeReadOnlyItem(const QString &text)
{
    QTableWidgetItem *it = new QTableWidgetItem(text);
    it->setFlags(it->flags() & ~Qt::ItemIsEditable);
    return it;
}

/*! 取表格中已选中且不重复的行号（升序）。 */
static QList<int> selectedRowsOf(QTableWidget *t)
{
    QList<int> rows;
    for (QTableWidgetItem *it : t->selectedItems())
    {
        if (!rows.contains(it->row()))
        {
            rows.append(it->row());
        }
    }
    std::sort(rows.begin(), rows.end());
    return rows;
}

SlaveView::SlaveView(QWidget *parent)
    : QWidget(parent)
    , m_hexAddr(true)
    , m_hexValue(false)
{
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(4,4,4,4);
    m_tabs = new QTabWidget(this);
    v->addWidget(m_tabs);

    for (int a = 0; a < 4; ++a)
    {
        setupTab(a);
        m_tabs->addTab(m_tables[a], areaInfo(a).name);
    }
}

void SlaveView::setupTab(int areaIndex)
{
    QTableWidget *t = new QTableWidget(0, 6, this);
    t->setContextMenuPolicy(Qt::CustomContextMenu);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::ExtendedSelection);
    t->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    t->verticalHeader()->setVisible(true);

    t->setHorizontalHeaderLabels({"寄存器名称", "寄存器地址", "读功能码", "数据类型", "字节序", "当前值"});
    t->horizontalHeader()->setStretchLastSection(true);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->setColumnWidth(ColName, 100);
    t->setColumnWidth(ColAddr, 100);
    t->setColumnWidth(ColFunc, 80);
    for (int c = ColType; c <= ColValue; ++c)
    {
        t->setColumnWidth(c, 100);
    }
    t->horizontalHeader()->setHighlightSections(false);
    t->verticalHeader()->setHighlightSections(false);
    int hdrH = t->horizontalHeader()->height();
    if (hdrH > 0)
    {
        t->verticalHeader()->setDefaultSectionSize(hdrH + 2);
    }
    t->setItemDelegateForColumn(ColType, new TypeDelegate(areaIndex, this, t));
    t->setItemDelegateForColumn(ColByteOrder, new ByteOrderDelegate(areaIndex, this, t));

    connect(t, &QTableWidget::customContextMenuRequested, this,
            [this, t, areaIndex](const QPoint &pos){ showAreaMenu(t, areaIndex, pos); });
    connect(t, &QTableWidget::itemChanged, this, &SlaveView::onItemChanged);
    m_tables[areaIndex] = t;
}

int SlaveView::areaOf(QTableWidget *table) const
{
    for (int a = 0; a < 4; ++a)
    {
        if (m_tables[a] == table)
        {
            return a;
        }
    }
    return -1;
}

int SlaveView::findRow(QTableWidget *table, int protoAddr) const
{
    int area = areaOf(table);
    if (area < 0)
    {
        return -1;
    }
    for (int r = 0; r < m_rows[area].size(); ++r)
    {
        if (m_rows[area][r].protoAddr == protoAddr)
        {
            return r;
        }
    }
    return -1;
}

int SlaveView::addRegisters(int areaIndex, int startAddr, int count,
                            DataType type, ByteOrder byteOrder)
{
    QTableWidget *t = m_tables[areaIndex];
    const AreaInfo &info = areaInfo(areaIndex);
    const int base = info.plcBase;

    QSet<int> existing;
    for (const RowData &rd : m_rows[areaIndex])
    {
        existing.insert(rd.protoAddr);
    }

    const int step = is32BitType(type) ? 2 : 1;
    QList<RowData> adds;
    int dup = 0;
    for (int i = 0; i < count; ++i)
    {
        int proto = startAddr + i * step;
        if (proto < 0 || proto > 65535)
        {
            continue;
        }
        if (is32BitType(type) && proto > 65534)
        {
            continue;
        }
        if (existing.contains(proto))
        {
            ++dup;
            continue;
        }
        RowData rd;
        rd.name = (areaIndex == 0)
                  ? QString::number(proto + base).rightJustified(5, '0')
                  : QString::number(proto + base);
        rd.plcAddr = proto + base;
        rd.protoAddr = proto;
        rd.type = type;
        rd.byteOrder = byteOrder;
        adds.append(rd);

        if (m_data)
        {
            m_data->ensureSize(areaIndex, proto + step);
        }
    }
    if (adds.isEmpty())
    {
        return dup;
    }

    t->setUpdatesEnabled(false);
    t->viewport()->setUpdatesEnabled(false);

    const int oldCount = m_rows[areaIndex].size();
    if (oldCount == 0 || adds.first().protoAddr >= m_rows[areaIndex].last().protoAddr)
    {
        m_rows[areaIndex] += adds;
        t->setRowCount(oldCount + adds.size());
        for (int k = 0; k < adds.size(); ++k)
        {
            fillRow(t, areaIndex, oldCount + k, adds[k]);
        }
    }
    else
    {
        int pos = 0;
        for (const RowData &rd : adds)
        {
            while (pos < m_rows[areaIndex].size()
                   && m_rows[areaIndex][pos].protoAddr < rd.protoAddr)
            {
                ++pos;
            }
            m_rows[areaIndex].insert(pos, rd);
            t->insertRow(pos);
            fillRow(t, areaIndex, pos, rd);
            ++pos;
        }
    }

    t->setUpdatesEnabled(true);
    t->viewport()->setUpdatesEnabled(true);
    return dup;
}

void SlaveView::fillRow(QTableWidget *t, int areaIndex, int r, const RowData &rd)
{
    QTableWidgetItem *name = new QTableWidgetItem(rd.name);
    name->setFlags(name->flags() | Qt::ItemIsEditable);
    t->setItem(r, ColName, name);
    t->setItem(r, ColAddr, makeReadOnlyItem(addrText(rd.protoAddr)));

    QTableWidgetItem *funcItem = makeReadOnlyItem(
        QString::number(areaInfo(areaIndex).readFunc).rightJustified(2, '0'));
    funcItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->setItem(r, ColFunc, funcItem);

    if (areaIndex == 0 || areaIndex == 1)
    {
        QTableWidgetItem *typeItem = new QTableWidgetItem(dataTypeText(TypeBIT));
        typeItem->setFlags(typeItem->flags() & ~Qt::ItemIsEditable);
        typeItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        t->setItem(r, ColType, typeItem);

        QTableWidgetItem *boItem = new QTableWidgetItem("-");
        boItem->setFlags(boItem->flags() & ~Qt::ItemIsEditable);
        boItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        t->setItem(r, ColByteOrder, boItem);
    }
    else
    {
        QTableWidgetItem *typeItem = new QTableWidgetItem(dataTypeText(rd.type));
        typeItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        t->setItem(r, ColType, typeItem);

        QTableWidgetItem *boItem = new QTableWidgetItem(byteOrderText(rd.byteOrder));
        boItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        t->setItem(r, ColByteOrder, boItem);
    }

    qint64 v = m_data ? m_data->pointValue(areaIndex, rd.protoAddr, rd.type, rd.byteOrder) : 0;
    t->setItem(r, ColValue, new QTableWidgetItem(valueText(rd.type, v)));
}

void SlaveView::setSlaveData(SlaveData *data)
{
    m_data = data;
}

DataType SlaveView::rowType(int area, int row) const
{
    if (area < 0 || area > 3 || row < 0 || row >= m_rows[area].size())
    {
        return TypeU16;
    }
    return m_rows[area][row].type;
}

void SlaveView::commitType(int area, int row, DataType tp)
{
    if (area < 0 || area > 3 || row < 0 || row >= m_rows[area].size())
    {
        return;
    }
    m_rows[area][row].type = tp;

    if (!byteOrderValidFor(tp, m_rows[area][row].byteOrder))
    {
        m_rows[area][row].byteOrder = is32BitType(tp) ? ByteOrderABCD : ByteOrderAB;
        if (QTableWidgetItem *it = m_tables[area]->item(row, ColByteOrder))
        {
            it->setText(byteOrderText(m_rows[area][row].byteOrder));
        }
    }
    refreshRow(area, row);
}

void SlaveView::commitByteOrder(int area, int row, ByteOrder bo)
{
    if (area < 0 || area > 3 || row < 0 || row >= m_rows[area].size())
    {
        return;
    }
    m_rows[area][row].byteOrder = bo;
    refreshRow(area, row);
}

void SlaveView::onItemChanged(QTableWidgetItem *item)
{
    if (!item)
    {
        return;
    }
    int area = areaOf(item->tableWidget());
    int row = item->row();
    if (area < 0 || row < 0 || row >= m_rows[area].size())
    {
        return;
    }
    if (item->column() == ColName)
    {
        m_rows[area][row].name = item->text();
    }
    else if (item->column() == ColValue)
    {
        commitValue(area, row);
    }
}

void SlaveView::commitValue(int area, int row)
{
    if (!m_data || row < 0 || row >= m_rows[area].size())
    {
        return;
    }
    QTableWidget *t = m_tables[area];
    QTableWidgetItem *item = t->item(row, ColValue);
    if (!item)
    {
        return;
    }
    RowData &rd = m_rows[area][row];
    QString txt = item->text().trimmed();
    if (txt.isEmpty())
    {
        refreshRow(area, row);
        return;
    }

    bool ok = false;
    qint64 val = 0;
    if (rd.type == TypeF32)
    {
        float f = txt.toFloat(&ok);
        quint32 bits = 0;
        std::memcpy(&bits, &f, sizeof(bits));
        val = (qint64)bits;
    }
    else
    {
        val = txt.startsWith("0x", Qt::CaseInsensitive)
              ? txt.mid(2).toLongLong(&ok, 16)
              : txt.toLongLong(&ok, 10);
    }
    if (!ok)
    {
        refreshRow(area, row);
        return;
    }
    m_data->setPointValue(area, rd.protoAddr, rd.type, rd.byteOrder, val);
}

void SlaveView::refreshRow(int area, int row)
{
    if (!m_data || area < 0 || area > 3 || row < 0 || row >= m_rows[area].size())
    {
        return;
    }
    QTableWidget *t = m_tables[area];
    const RowData &rd = m_rows[area][row];
    qint64 v = m_data->pointValue(area, rd.protoAddr, rd.type, rd.byteOrder);

    t->blockSignals(true);
    if (QTableWidgetItem *it = t->item(row, ColValue))
    {
        it->setText(valueText(rd.type, v));
    }
    if (QTableWidgetItem *it = t->item(row, ColAddr))
    {
        it->setText(addrText(rd.protoAddr));
    }
    t->blockSignals(false);
}

void SlaveView::refreshAll()
{
    for (int a = 0; a < 4; ++a)
    {
        for (int r = 0; r < m_rows[a].size(); ++r)
        {
            refreshRow(a, r);
        }
    }
}

void SlaveView::onPointChanged(int area, int addr)
{
    if (area < 0 || area > 3)
    {
        return;
    }
    if (addr < 0)
    {
        refreshAll();
        return;
    }
    int row = findRow(m_tables[area], addr);
    if (row >= 0)
    {
        refreshRow(area, row);
    }
}

QString SlaveView::addrText(int protoAddr) const
{
    return m_hexAddr ? formatAddr(protoAddr) : QString::number(protoAddr);
}

void SlaveView::setAddrHex(bool hex)
{
    if (m_hexAddr == hex)
    {
        return;
    }
    m_hexAddr = hex;
    for (int a = 0; a < 4; ++a)
    {
        for (int r = 0; r < m_rows[a].size(); ++r)
        {
            if (QTableWidgetItem *it = m_tables[a]->item(r, ColAddr))
            {
                it->setText(addrText(m_rows[a][r].protoAddr));
            }
        }
    }
}

QString SlaveView::valueText(DataType type, qint64 value) const
{
    if (type == TypeBIT)
    {
        return QString::number(value);
    }
    if (type == TypeF32)
    {
        quint32 bits = (quint32)value;
        float f;
        std::memcpy(&f, &bits, sizeof(f));
        return QString::number(f, 'g', 7);
    }
    if (m_hexValue)
    {
        if (is32BitType(type))
        {
            return QString("0x%1").arg((quint32)value, 8, 16, QLatin1Char('0'));
        }
        return QString("0x%1").arg((quint16)value, 4, 16, QLatin1Char('0'));
    }
    return QString::number(value);
}

void SlaveView::setValueHex(bool hex)
{
    if (m_hexValue == hex || !m_data)
    {
        return;
    }
    m_hexValue = hex;
    for (int a = 0; a < 4; ++a)
    {
        for (int r = 0; r < m_rows[a].size(); ++r)
        {
            refreshRow(a, r);
        }
    }
}

void SlaveView::showAreaMenu(QTableWidget *t, int area, const QPoint &pos)
{
    QMenu menu(this);
    QAction *addAct = menu.addAction("添加点位...");
    QAction *delAct = menu.addAction("删除点位");
    delAct->setEnabled(!t->selectedItems().isEmpty());

    menu.addSeparator();
    QAction *clearAct = menu.addAction("清空列表");
    clearAct->setEnabled(t->rowCount() > 0);

    menu.addSeparator();
    QMenu *fmtMenu = menu.addMenu("地址格式");
    QActionGroup *fmtGroup = new QActionGroup(&menu);
    QAction *hexAct = fmtMenu->addAction("16进制");
    QAction *decAct = fmtMenu->addAction("10进制");
    for (QAction *a : {hexAct, decAct}) { a->setCheckable(true); a->setActionGroup(fmtGroup); }
    hexAct->setChecked(m_hexAddr);
    decAct->setChecked(!m_hexAddr);

    QMenu *valMenu = menu.addMenu("数值格式");
    QActionGroup *valGroup = new QActionGroup(&menu);
    QAction *hexValAct = valMenu->addAction("16进制");
    QAction *decValAct = valMenu->addAction("10进制");
    for (QAction *a : {hexValAct, decValAct}) { a->setCheckable(true); a->setActionGroup(valGroup); }
    hexValAct->setChecked(m_hexValue);
    decValAct->setChecked(!m_hexValue);

    QAction *chosen = menu.exec(t->viewport()->mapToGlobal(pos));
    if (chosen == addAct)
    {
        onAddPointsInArea(area);
    }
    else if (chosen == delAct)
    {
        onDeleteRowsInArea(area, t);
    }
    else if (chosen == clearAct)
    {
        onClearArea(area, t);
    }
    else if (chosen == hexAct)
    {
        setAddrHex(true);
    }
    else if (chosen == decAct)
    {
        setAddrHex(false);
    }
    else if (chosen == hexValAct)
    {
        setValueHex(true);
    }
    else if (chosen == decValAct)
    {
        setValueHex(false);
    }
}

void SlaveView::onAddPointsInArea(int area)
{
    AddRegisterDialog dlg(area, this);
    if (dlg.exec() == QDialog::Accepted)
    {
        int skipped = addRegisters(area, dlg.startAddr(), dlg.count(),
                                   dlg.dataType(), dlg.byteOrder());
        if (skipped > 0)
        {
            QMessageBox::information(this, "添加点位",
                QString("已跳过 %1 个与现有点位重复的地址。").arg(skipped));
        }
    }
}

void SlaveView::onDeleteRowsInArea(int area, QTableWidget *t)
{
    QList<int> rows = selectedRowsOf(t);
    if (rows.isEmpty())
    {
        return;
    }
    for (int i = rows.size() - 1; i >= 0; --i)
    {
        int r = rows[i];
        if (r >= 0 && r < m_rows[area].size())
        {
            m_rows[area].removeAt(r);
            t->removeRow(r);
        }
    }
}

void SlaveView::onClearArea(int area, QTableWidget *t)
{
    if (QMessageBox::question(this, "清空列表",
            QString("确定清空 %1 的全部点位吗？").arg(areaInfo(area).name))
        != QMessageBox::Yes)
    {
        return;
    }
    m_rows[area].clear();
    t->setRowCount(0);
}

// TypeDelegate

TypeDelegate::TypeDelegate(int area, SlaveView *owner, QObject *parent)
    : QStyledItemDelegate(parent), m_area(area), m_owner(owner)
{
}

QWidget *TypeDelegate::createEditor(QWidget *parent,
                                    const QStyleOptionViewItem &,
                                    const QModelIndex &index) const
{
    QComboBox *cb = new QComboBox(parent);
    cb->addItems(dataTypeTextsFor(m_owner->rowType(m_area, index.row())));

    TypeDelegate *self = const_cast<TypeDelegate *>(this);
    connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), self,
            [self, cb]{ self->commitData(cb); self->closeEditor(cb); });
    return cb;
}

void TypeDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    QComboBox *cb = qobject_cast<QComboBox *>(editor);
    if (!cb)
    {
        return;
    }
    cb->blockSignals(true);
    cb->setCurrentIndex(qMax(0, cb->findText(index.model()->data(index, Qt::EditRole).toString())));
    cb->blockSignals(false);
}

void TypeDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                const QModelIndex &index) const
{
    QComboBox *cb = qobject_cast<QComboBox *>(editor);
    if (!cb)
    {
        return;
    }
    QString txt = cb->currentText();
    model->setData(index, txt, Qt::EditRole);
    m_owner->commitType(m_area, index.row(), dataTypeFromText(txt));
}

// ByteOrderDelegate

ByteOrderDelegate::ByteOrderDelegate(int area, SlaveView *owner, QObject *parent)
    : QStyledItemDelegate(parent), m_area(area), m_owner(owner)
{
}

QWidget *ByteOrderDelegate::createEditor(QWidget *parent,
                                         const QStyleOptionViewItem &,
                                         const QModelIndex &index) const
{
    QComboBox *cb = new QComboBox(parent);
    cb->addItems(byteOrderTextsFor(m_owner->rowType(m_area, index.row())));

    ByteOrderDelegate *self = const_cast<ByteOrderDelegate *>(this);
    connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), self,
            [self, cb]{ self->commitData(cb); self->closeEditor(cb); });
    return cb;
}

void ByteOrderDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    QComboBox *cb = qobject_cast<QComboBox *>(editor);
    if (!cb)
    {
        return;
    }
    cb->blockSignals(true);
    cb->setCurrentIndex(qMax(0, cb->findText(index.model()->data(index, Qt::EditRole).toString())));
    cb->blockSignals(false);
}

void ByteOrderDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                     const QModelIndex &index) const
{
    QComboBox *cb = qobject_cast<QComboBox *>(editor);
    if (!cb)
    {
        return;
    }
    QString txt = cb->currentText();
    model->setData(index, txt, Qt::EditRole);
    m_owner->commitByteOrder(m_area, index.row(), byteOrderFromText(txt));
}
