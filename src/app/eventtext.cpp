#include "app/eventtext.h"

namespace civ {

QString EventText::address(quint8 value)
{
    return QStringLiteral("%1h").arg(value, 2, 16, QLatin1Char('0')).toUpper().replace('H', 'h');
}

QString EventText::route(const BusEvent &event)
{
    if (event.type != BusEvent::Type::Frame)
        return {};
    return QStringLiteral("%1 → %2").arg(address(event.from()), address(event.to()));
}

QString EventText::decoded(const BusEvent &event)
{
    if (event.type != BusEvent::Type::Frame)
        return {};
    // Commands are decoded from the device catalog from package P08 on.
    const QByteArray payload = event.payload();
    if (payload == "\xFB")
        return tr("OK");
    if (payload == "\xFA")
        return tr("NG (rejected)");
    return QStringLiteral("–");
}

QString EventText::discardReason(DiscardReason reason)
{
    switch (reason) {
    case DiscardReason::None: break;
    case DiscardReason::MissingEnd: return tr("no end of frame (FD)");
    case DiscardReason::TooShort: return tr("too short");
    case DiscardReason::TooLong: return tr("too long");
    case DiscardReason::BadPreamble: return tr("only one FE");
    case DiscardReason::Jammed: return tr("interrupted by FC");
    case DiscardReason::Garbage: return tr("bytes outside a frame");
    }
    return {};
}

QString EventText::evaluation(const BusEvent &event, quint8 controllerAddress)
{
    switch (event.type) {
    case BusEvent::Type::Frame:
        switch (classifyFrame(event, controllerAddress)) {
        case FrameOrigin::Broadcast: return tr("• broadcast");
        case FrameOrigin::Foreign: return tr("• foreign, counted");
        case FrameOrigin::ToController: return tr("• to our address, not requested by us");
        case FrameOrigin::AddressConflict: return tr("⚠ our address is used by others");
        }
        break;
    case BusEvent::Type::Discarded: return tr("✗ discarded: %1").arg(discardReason(event.reason));
    case BusEvent::Type::Jammer: return tr("⚠ collision signal (FC) from others");
    case BusEvent::Type::SentSelfTest: return tr("✓ self-test sent, echo ok");
    case BusEvent::Type::SentJammer: return tr("⚠ FC sent after collision");
    case BusEvent::Type::Collision: return tr("✗ collision: echo differs");
    case BusEvent::Type::SelfTestResult: return tr("• self-test finished");
    case BusEvent::Type::ConnectionLost: return tr("✗ connection lost: %1").arg(event.text);
    case BusEvent::Type::ConnectionRestored: return tr("✓ connected again: %1").arg(event.text);
    case BusEvent::Type::Note: return tr("⚠ %1").arg(event.text);
    }
    return {};
}

Severity EventText::severity(const BusEvent &event, quint8 controllerAddress)
{
    switch (event.type) {
    case BusEvent::Type::Frame:
        return classifyFrame(event, controllerAddress) == FrameOrigin::AddressConflict
            ? Severity::Warning
            : Severity::Info;
    case BusEvent::Type::Discarded:
    case BusEvent::Type::Collision:
    case BusEvent::Type::ConnectionLost: return Severity::Error;
    case BusEvent::Type::Jammer:
    case BusEvent::Type::SentJammer:
    case BusEvent::Type::Note: return Severity::Warning;
    case BusEvent::Type::SentSelfTest:
    case BusEvent::Type::ConnectionRestored: return Severity::Ok;
    case BusEvent::Type::SelfTestResult: return Severity::Info;
    }
    return Severity::Info;
}

} // namespace civ
