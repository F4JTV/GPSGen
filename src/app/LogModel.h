#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QVector>

class LogModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY countChanged)

public:
    enum Roles { TimeRole = Qt::UserRole + 1, TextRole, ErrorRole };

    explicit LogModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_entries.size(); }
    QString lastError() const { return m_lastError; }

    void append(const QString &text, bool error);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QString allText() const;

signals:
    void countChanged();

private:
    struct Entry
    {
        QDateTime time;
        QString text;
        bool error;
    };
    QVector<Entry> m_entries;
    QString m_lastError;
};
