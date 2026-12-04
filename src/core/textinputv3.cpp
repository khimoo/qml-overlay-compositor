// SPDX-License-Identifier: GPL-3.0-or-later
#include "textinputv3.h"

#include <QInputMethodEvent>

namespace qoc {

void TextInputV3Model::enable()
{
    // The protocol resets all state on enable, so whatever follows it in the same commit
    // lands on a clean slate.
    m_pending = TextInputV3State{.enabled = true};
}

void TextInputV3Model::disable()
{
    m_pending = TextInputV3State{};
}

void TextInputV3Model::setSurroundingText(const QString &text, int cursorByte, int anchorByte)
{
    m_pending.surrounding = SurroundingText{text, cursorByte, anchorByte};
}

void TextInputV3Model::setTextChangeCause(quint32 cause)
{
    m_pending.changeCause = cause;
}

void TextInputV3Model::setContentType(quint32 hint, quint32 purpose)
{
    m_pending.contentHint = hint;
    m_pending.contentPurpose = purpose <= quint32(ContentPurpose::Terminal) ? ContentPurpose(purpose)
                                                                            : ContentPurpose::Normal;
}

void TextInputV3Model::setCursorRectangle(const QRect &rect)
{
    m_pending.cursorRectangle = rect;
}

TextInputV3Model::CommitResult TextInputV3Model::commit()
{
    ++m_serial;
    const bool wasEnabled = m_current.enabled;
    m_current = m_pending;
    m_pending.changeCause = kChangeCauseInputMethod;
    return {.enabledChanged = wasEnabled != m_current.enabled};
}

void TextInputV3Model::leave()
{
    m_current = TextInputV3State{};
    m_pending = TextInputV3State{};
}

int utf8OffsetToIndex(const QString &text, int byteOffset)
{
    const QByteArray utf8 = text.toUtf8();
    qsizetype end = qBound(0, byteOffset, int(utf8.size()));
    while (end > 0 && end < utf8.size() && (uchar(utf8[end]) & 0xC0) == 0x80)
        --end;
    return int(QString::fromUtf8(utf8.left(end)).size());
}

int indexToUtf8Offset(QStringView text, int index)
{
    return int(text.first(qBound(0, index, int(text.size()))).toUtf8().size());
}

TextInputV3Events translateInputMethodEvent(const QInputMethodEvent &event, const TextInputV3State &state,
                                            const QString &previousPreedit)
{
    TextInputV3Events out;

    if (event.replacementLength() > 0 && state.surrounding) {
        const SurroundingText &s = *state.surrounding;
        const int cursor = utf8OffsetToIndex(s.text, s.cursorByte);
        const int start = qBound(0, cursor + event.replacementStart(), int(s.text.size()));
        const int end = qBound(start, start + event.replacementLength(), int(s.text.size()));
        const QStringView text(s.text);
        const auto bytes = [&](int from, int to) { return quint32(text.sliced(from, to - from).toUtf8().size()); };
        out.deleteSurrounding = {bytes(qMin(start, cursor), cursor), bytes(cursor, qMax(end, cursor))};
    }

    if (!event.commitString().isEmpty())
        out.commitString = event.commitString();

    const QString &preedit = event.preeditString();
    if (!preedit.isEmpty()) {
        Preedit p{.text = preedit, .cursorBegin = -1, .cursorEnd = -1};
        bool cursorGiven = false;
        for (const QInputMethodEvent::Attribute &a : event.attributes()) {
            if (a.type != QInputMethodEvent::Cursor)
                continue;
            cursorGiven = true;
            if (a.length != 0)
                p.cursorBegin = p.cursorEnd = indexToUtf8Offset(preedit, a.start);
        }
        if (!cursorGiven)
            p.cursorBegin = p.cursorEnd = int(preedit.toUtf8().size());
        out.preedit = p;
    }

    out.needsDone = out.deleteSurrounding || out.commitString || out.preedit || !previousPreedit.isEmpty();
    return out;
}

Qt::InputMethodHints toQtHints(quint32 hint, ContentPurpose purpose)
{
    Qt::InputMethodHints h;
    if (hint & ContentHint::HiddenText)
        h |= Qt::ImhHiddenText;
    if (hint & ContentHint::SensitiveData)
        h |= Qt::ImhSensitiveData | Qt::ImhNoPredictiveText;
    if (!(hint & ContentHint::Completion))
        h |= Qt::ImhNoPredictiveText;
    if (!(hint & ContentHint::AutoCapitalization))
        h |= Qt::ImhNoAutoUppercase;
    if (hint & ContentHint::Lowercase)
        h |= Qt::ImhPreferLowercase;
    if (hint & ContentHint::Uppercase)
        h |= Qt::ImhPreferUppercase;
    if (hint & ContentHint::Latin)
        h |= Qt::ImhLatinOnly;
    if (hint & ContentHint::Multiline)
        h |= Qt::ImhMultiLine;

    switch (purpose) {
    case ContentPurpose::Digits:
    case ContentPurpose::Pin:
        h |= Qt::ImhDigitsOnly;
        break;
    case ContentPurpose::Number:
        h |= Qt::ImhFormattedNumbersOnly;
        break;
    case ContentPurpose::Phone:
        h |= Qt::ImhDialableCharactersOnly;
        break;
    case ContentPurpose::Url:
        h |= Qt::ImhUrlCharactersOnly;
        break;
    case ContentPurpose::Email:
        h |= Qt::ImhEmailCharactersOnly;
        break;
    case ContentPurpose::Password:
        h |= Qt::ImhHiddenText | Qt::ImhSensitiveData | Qt::ImhNoPredictiveText;
        break;
    case ContentPurpose::Date:
        h |= Qt::ImhDate;
        break;
    case ContentPurpose::Time:
        h |= Qt::ImhTime;
        break;
    case ContentPurpose::Datetime:
        h |= Qt::ImhDate | Qt::ImhTime;
        break;
    case ContentPurpose::Normal:
    case ContentPurpose::Alpha:
    case ContentPurpose::Name:
    case ContentPurpose::Terminal:
        break;
    }
    return h;
}

QVariant answerInputMethodQuery(const TextInputV3State &state, Qt::InputMethodQuery query)
{
    switch (query) {
    case Qt::ImEnabled:
        return state.enabled;
    case Qt::ImHints:
        return int(toQtHints(state.contentHint, state.contentPurpose));
    case Qt::ImSurroundingText:
        return state.surrounding ? state.surrounding->text : QString();
    case Qt::ImCursorPosition:
        return state.surrounding ? utf8OffsetToIndex(state.surrounding->text, state.surrounding->cursorByte) : 0;
    case Qt::ImAnchorPosition:
        return state.surrounding ? utf8OffsetToIndex(state.surrounding->text, state.surrounding->anchorByte) : 0;
    case Qt::ImCurrentSelection: {
        if (!state.surrounding)
            return QString();
        const int a = utf8OffsetToIndex(state.surrounding->text, state.surrounding->cursorByte);
        const int b = utf8OffsetToIndex(state.surrounding->text, state.surrounding->anchorByte);
        return state.surrounding->text.mid(qMin(a, b), qAbs(a - b));
    }
    default:
        return {};
    }
}

} // namespace qoc
