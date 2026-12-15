#include "LogModel.h"

#include <QDebug>

namespace {
constexpr int kMaxEntries = 500;
}

LogModel::LogModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int LogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant LogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    // newest first
    const Entry &e = m_entries[count() - 1 - index.row()];
    switch (role) {
    case TimeRole:
        return e.time.toString(QStringLiteral("HH:mm:ss"));
    case TextRole:
        return e.text;
    case ErrorRole:
        return e.error;
    default:
        return {};
    }
}

QHash<int, QByteArray> LogModel::roleNames() const
{
    return {{TimeRole, "time"}, {TextRole, "text"}, {ErrorRole, "isError"}};
}

void LogModel::append(const QString &text, bool error)
{
    qInfo().noquote() << (error ? "[error]" : "[info]") << text;
    if (count() >= kMaxEntries) {
        beginRemoveRows(QModelIndex(), count() - 1, count() - 1);
        m_entries.removeFirst();
        endRemoveRows();
    }
    beginInsertRows(QModelIndex(), 0, 0);
    m_entries.append({QDateTime::currentDateTime(), text, error});
    endInsertRows();
    if (error)
        m_lastError = text;
    emit countChanged();
}

void LogModel::clear()
{
    beginResetModel();
    m_entries.clear();
    m_lastError.clear();
    endResetModel();
    emit countChanged();
}

QString LogModel::allText() const
{
    QString s;
    for (const Entry &e : m_entries)
        s += QStringLiteral("%1 %2%3\n")
                 .arg(e.time.toString(QStringLiteral("HH:mm:ss")), e.error ? QStringLiteral("ERROR ") : QString(), e.text);
    return s;
}
