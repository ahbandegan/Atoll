#pragma once

#include "../IGlobalShortcuts.h"
#include <QAbstractNativeEventFilter>
#include <QVector>

namespace Atoll {

class LinuxGlobalShortcuts : public IGlobalShortcuts, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    explicit LinuxGlobalShortcuts(QObject *parent = nullptr);
    ~LinuxGlobalShortcuts() override;

    bool registerShortcut(const QString &id,
                          const QString &sequence,
                          std::function<void()> callback) override;
    void unregisterAll() override;
    QString backendName() const override;

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

private:
    struct GrabEntry {
        QString id;
        unsigned int keycode = 0;
        unsigned int modifiers = 0;
        std::function<void()> callback;
    };
    QVector<GrabEntry> m_entries;
    bool m_filterInstalled = false;
};

} // namespace Atoll
