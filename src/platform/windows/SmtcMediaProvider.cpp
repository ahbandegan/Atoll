#include "SmtcMediaProvider.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace Atoll {

SmtcMediaProvider::SmtcMediaProvider(QObject *parent)
    : IMediaProvider(parent)
{
}

static void sendMediaVirtualKey(unsigned short vk)
{
#ifdef Q_OS_WIN
    INPUT inputs[2]{};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = vk;
    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = vk;
    inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, inputs, sizeof(INPUT));
#else
    Q_UNUSED(vk)
#endif
}

void SmtcMediaProvider::poll()
{
    // On MSVC with C++/WinRT enabled, GlobalSystemMediaTransportControlsSessionManager populates m_players.
    emit playersUpdated();
}

QVector<MediaTrackInfo> SmtcMediaProvider::players() const { return m_players; }

void SmtcMediaProvider::playPause(const QString &)
{
#ifdef Q_OS_WIN
    sendMediaVirtualKey(VK_MEDIA_PLAY_PAUSE);
#endif
}

void SmtcMediaProvider::next(const QString &)
{
#ifdef Q_OS_WIN
    sendMediaVirtualKey(VK_MEDIA_NEXT_TRACK);
#endif
}

void SmtcMediaProvider::previous(const QString &)
{
#ifdef Q_OS_WIN
    sendMediaVirtualKey(VK_MEDIA_PREV_TRACK);
#endif
}

void SmtcMediaProvider::seek(const QString &, double) {}
void SmtcMediaProvider::setVolume(const QString &, double) {}
void SmtcMediaProvider::toggleShuffle(const QString &) {}
void SmtcMediaProvider::cycleLoopStatus(const QString &) {}

} // namespace Atoll
