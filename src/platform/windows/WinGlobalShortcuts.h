#pragma once

#include "../IGlobalShortcuts.h"
#include <QAbstractNativeEventFilter>
#include <QHash>

namespace Atoll {

class WinGlobalShortcuts : public IGlobalShortcuts, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    explicit WinGlobalShortcuts(QObject *parent = nullptr);
    ~WinGlobalShortcuts() override;

    bool registerShortcut(const QString &id,
                          const QString &sequence,
                          std::function<void()> callback) override;
    void unregisterAll() override;
    QString backendName() const override;

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

private:
    int m_nextAtomId = 1000;
    QHash<int, std::function<void()>> m_callbacks;
};

} // namespace Atoll
