// SPDX-License-Identifier: GPL-3.0-only
#include "Bridge.h"
#include "engraving/dom/durationtype.h"
#include "importexport/musicxml/internal/shared/musicxmlsupport.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/infrastructure/mscreader.h"
#include "engraving/infrastructure/mscwriter.h"
#include "global/io/buffer.h"
#include <stdexcept>

namespace quill
{
using namespace mu::engraving;
using muse::io::Buffer;

int durationTicks(int denominator)
{
    if (denominator < 1 || denominator > 64 || (denominator & (denominator - 1)))
        throw std::invalid_argument("Unsupported note value");
    return TDuration(Fraction(1, denominator)).fraction().ticks();
}

int spelling(int pitch)
{
    if (!pitchIsValid(pitch))
        throw std::invalid_argument("Pitch outside MIDI range");
    return pitch2tpc(pitch, Key::C, Prefer::NEAREST);
}

int staffStep(int pitch)
{
    const int tpc = spelling(pitch);
    return 7 * (playingOctave(pitch, tpc) - 4) + tpc2step(tpc);
}

static std::string copyBytes(const muse::ByteArray &data)
{
    return {reinterpret_cast<const char *>(data.constData()), data.size()};
}

std::string compressScore(const std::string &xml)
{
    Buffer buffer;
    MscWriter::Params params;
    params.device = &buffer;
    MscWriter writer(params);
    if (!writer.open())
        throw std::runtime_error("Cannot create MSCZ");
    writer.writeScoreFile(muse::ByteArray(xml.data(), xml.size()));
    writer.close();
    if (writer.hasError())
        throw std::runtime_error("Cannot write MSCZ");
    return copyBytes(buffer.data());
}

// Only used for the in-memory self-test on data we just wrote.
std::string readOwnArchive(const std::string &bytes)
{
    Buffer buffer(reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size());
    MscReader::Params params;
    params.device = &buffer;
    MscReader reader(params);
    if (!reader.open())
        throw std::runtime_error("Cannot read MSCZ");
    return copyBytes(reader.readScoreFile());
}

int xmlTicks(const std::string &type, int dots)
{
    auto f =
        mu::iex::musicxml::MusicXmlSupport::calculateFraction(muse::String::fromStdString(type), dots, 1, 1);
    return f.isValid() ? f.ticks() : 0;
}

bool engineCheck()
{
    const std::string xml =
        R"(<museScore version="4.70"><Score><Division>480</Division></Score></museScore>)";
    return durationTicks(4) == 480 && spelling(60) == 14 && staffStep(69) == 5 &&
           readOwnArchive(compressScore(xml)) == xml;
}
} // namespace quill
