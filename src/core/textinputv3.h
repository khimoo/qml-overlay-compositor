// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QRect>
#include <QString>
#include <QVariant>
#include <optional>

class QInputMethodEvent;

namespace qoc {

// Values from text-input-unstable-v3.xml.
enum class ContentPurpose : quint32 {
    Normal = 0, Alpha, Digits, Number, Phone, Url, Email, Name, Password, Pin, Date, Time, Datetime, Terminal,
};
namespace ContentHint {
enum : quint32 {
    Completion = 0x1, Spellcheck = 0x2, AutoCapitalization = 0x4, Lowercase = 0x8, Uppercase = 0x10,
    Titlecase = 0x20, HiddenText = 0x40, SensitiveData = 0x80, Latin = 0x100, Multiline = 0x200,
};
}
constexpr quint32 kChangeCauseInputMethod = 0;

struct SurroundingText {
    QString text;
    // Byte offsets into the UTF-8 encoding of `text`, as the protocol sends them.
    int cursorByte = 0;
    int anchorByte = 0;

    friend bool operator==(const SurroundingText &, const SurroundingText &) = default;
};

struct TextInputV3State {
    bool enabled = false;
    std::optional<SurroundingText> surrounding;
    quint32 changeCause = kChangeCauseInputMethod;
    quint32 contentHint = 0;
    ContentPurpose contentPurpose = ContentPurpose::Normal;
    // Surface-local coordinates.
    std::optional<QRect> cursorRectangle;

    friend bool operator==(const TextInputV3State &, const TextInputV3State &) = default;
};

// Double-buffered client state of one zwp_text_input_v3 object (protocol version 1).
// Requests edit the pending state; commit() makes it current.
class TextInputV3Model
{
public:
    void enable();
    void disable();
    void setSurroundingText(const QString &text, int cursorByte, int anchorByte);
    void setTextChangeCause(quint32 cause);
    void setContentType(quint32 hint, quint32 purpose);
    void setCursorRectangle(const QRect &rect);

    struct CommitResult {
        bool enabledChanged = false;
    };
    CommitResult commit();

    // The surface lost keyboard focus: nothing the client sent before applies any more.
    void leave();

    const TextInputV3State &current() const { return m_current; }
    // Value of the `serial` argument of the next done event: the number of commits so far.
    quint32 serial() const { return m_serial; }

private:
    TextInputV3State m_current;
    TextInputV3State m_pending;
    quint32 m_serial = 0;
};

struct Preedit {
    QString text;
    // Byte offsets into the UTF-8 preedit; both -1 hides the cursor.
    int cursorBegin = -1;
    int cursorEnd = -1;

    friend bool operator==(const Preedit &, const Preedit &) = default;
};

// The events one QInputMethodEvent turns into, in the order the protocol's done event applies them.
struct TextInputV3Events {
    std::optional<std::pair<quint32, quint32>> deleteSurrounding; // bytes before, after the cursor
    std::optional<QString> commitString;
    std::optional<Preedit> preedit;
    bool needsDone = false;
};

// `previousPreedit` is the preedit currently shown by the client. A done event without a
// preedit_string clears it, so a non-empty preedit is resent on every event.
TextInputV3Events translateInputMethodEvent(const QInputMethodEvent &event, const TextInputV3State &state,
                                            const QString &previousPreedit);

// Answers a host QInputMethod query from the client state. Positions are converted from the
// protocol's UTF-8 byte offsets to QString indices. ImCursorRectangle is left to the caller,
// which knows the surface's place in the scene.
QVariant answerInputMethodQuery(const TextInputV3State &state, Qt::InputMethodQuery query);

Qt::InputMethodHints toQtHints(quint32 contentHint, ContentPurpose purpose);

int utf8OffsetToIndex(const QString &text, int byteOffset);
int indexToUtf8Offset(QStringView text, int index);

} // namespace qoc
