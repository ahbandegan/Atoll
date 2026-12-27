#pragma once

#include <QObject>
#include <QString>
#include <functional>

namespace Atoll {

class IGlobalShortcuts : public QObject {
    Q_OBJECT
public:
    explicit IGlobalShortcuts(QObject *parent = nullptr) : QObject(parent) {}
    ~IGlobalShortcuts() override = default;

    virtual bool registerShortcut(const QString &id,
                                  const QString &sequence,
                                  std::function<void()> callback) = 0;
    virtual void unregisterAll() = 0;
    virtual QString backendName() const = 0;
};

} // namespace Atoll
