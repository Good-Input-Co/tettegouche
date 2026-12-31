/*
    SPDX-FileCopyrightText: 2026 Jared Carlson
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QFileInfo>
#include <QString>

// Where the optional voice package puts its program and its speech model, for
// Search and the panel's microphone, which run it and show nothing of it where
// it is not there. Fixed paths, never searched for along PATH: this is a
// program that hears.
namespace VoicePlace {
inline constexpr auto Program = "/usr/lib/shuffle-voice/shuffle-voice";
inline constexpr auto Model = "/usr/share/shuffle-voice/english";
inline bool installed()
{
    return QFileInfo(QString::fromLatin1(Program)).isExecutable() && QFileInfo::exists(QString::fromLatin1(Model));
}
}
