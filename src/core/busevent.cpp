#include "core/busevent.h"

namespace civ {

int BusEvent::preambleLength() const
{
    int length = 0;
    while (length < data.size() && static_cast<quint8>(data.at(length)) == kPreamble)
        ++length;
    return length;
}

quint8 BusEvent::byteAfterPreamble(int index) const
{
    const int position = preambleLength() + index;
    return position < data.size() ? static_cast<quint8>(data.at(position)) : 0;
}

QByteArray BusEvent::payload() const
{
    const int begin = preambleLength() + 2;
    return data.mid(begin, qMax(0, int(data.size()) - begin - 1));
}

FrameOrigin classifyFrame(const BusEvent &frame, quint8 controllerAddress)
{
    // The program sends no frames before package P12, so a frame with our address as sender
    // always comes from another participant.
    if (frame.from() == controllerAddress)
        return FrameOrigin::AddressConflict;
    if (frame.to() == 0x00)
        return FrameOrigin::Broadcast;
    if (frame.to() == controllerAddress)
        return FrameOrigin::ToController;
    return FrameOrigin::Foreign;
}

} // namespace civ
