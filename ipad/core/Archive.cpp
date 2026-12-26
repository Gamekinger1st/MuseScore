// SPDX-License-Identifier: GPL-3.0-only
#include "Bridge.h"
#include "global/io/buffer.h"
#include "global/serialization/zipwriter.h"
#include "thirdparty/pugixml/pugixml.hpp"
#include <zlib.h>
#include <map>
#include <stdexcept>
#include <string_view>

namespace quill
{
using namespace std;
string compressMusicXML(const string &xml)
{
    muse::io::Buffer buffer;
    if (!buffer.open(muse::io::IODevice::WriteOnly))
        throw runtime_error("Cannot create MXL");
    muse::ZipWriter writer(&buffer);
    writer.addFile(
        "META-INF/container.xml",
        muse::ByteArray(
            R"(<container><rootfiles><rootfile full-path="score.musicxml" media-type="application/vnd.recordare.musicxml+xml"/></rootfiles></container>)"));
    writer.addFile("score.musicxml", muse::ByteArray(xml.data(), xml.size()));
    writer.close();
    if (writer.hasError())
        throw runtime_error("Cannot write MXL");
    return {reinterpret_cast<const char *>(buffer.data().constData()), buffer.data().size()};
}

// Imported ZIPs are never extracted to disk. Bound allocations before inflating and
// verify both the declared size and CRC. Only the manifest and main score are read.
string unpack(const string &bytes)
{
    const string_view zip(bytes);
    auto invalid = [] { return invalid_argument("Invalid or unsupported ZIP score"); };
    auto word = [&](size_t i) -> uint32_t {
        if (i + 2 > zip.size())
            throw invalid();
        return uint8_t(zip[i]) | uint32_t(uint8_t(zip[i + 1])) << 8;
    };
    auto number = [&](size_t i) { return word(i) | (word(i + 2) << 16); };
    auto end = zip.rfind("PK\005\006");
    if (end == string::npos || end + 22 > zip.size() || word(end + 4) || word(end + 6) ||
        word(end + 10) > 2048 || end + 22 + word(end + 20) != zip.size())
        throw invalid();
    size_t p = number(end + 16);
    map<string, size_t> entries;
    string score;
    for (uint32_t i = 0; i < word(end + 10); ++i) {
        if (p + 46 > end || number(p) != 0x02014b50)
            throw invalid();
        string name(zip.substr(p + 46, word(p + 28)));
        if (!entries.emplace(name, p).second)
            throw invalid();
        if (name.find('/') == string::npos && name.size() > 5 && name.substr(name.size() - 5) == ".mscx") {
            if (!score.empty())
                throw invalid();
            score = name;
        }
        p += 46 + word(p + 28) + word(p + 30) + word(p + 32);
    }
    if (p != end)
        throw invalid();
    auto data = [&](const string &name, size_t limit) {
        if (!entries.count(name))
            throw invalid();
        size_t entry = entries.at(name), local = number(entry + 42);
        size_t compressed = number(entry + 20), size = number(entry + 24);
        auto method = word(entry + 10);
        if (!size || size > limit || word(entry + 8) & 1 || number(local) != 0x04034b50 ||
            word(local + 8) != method || zip.substr(local + 30, word(local + 26)) != name)
            throw invalid();
        size_t start = local + 30 + word(local + 26) + word(local + 28);
        if (start + compressed > number(end + 16))
            throw invalid();
        string out(size, '\0');
        if (method == 0 && size == compressed)
            out.assign(zip.data() + start, size);
        else if (method == 8) {
            z_stream stream{};
            stream.next_in = (Bytef *)(zip.data() + start);
            stream.avail_in = static_cast<uInt>(compressed);
            stream.next_out = (Bytef *)out.data();
            stream.avail_out = static_cast<uInt>(size);
            if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
                throw invalid();
            int result = inflate(&stream, Z_FINISH);
            inflateEnd(&stream);
            if (result != Z_STREAM_END || stream.total_out != size || stream.total_in != compressed)
                throw invalid();
        } else
            throw invalid();
        if (crc32(0, (const Bytef *)out.data(), size) != number(entry + 16))
            throw invalid();
        return out;
    };
    if (score.empty()) {
        auto manifest = data("META-INF/container.xml", 65536);
        pugi::xml_document doc;
        if (!doc.load_buffer(manifest.data(), manifest.size()))
            throw invalid();
        score = doc.child("container").child("rootfiles").child("rootfile").attribute("full-path").value();
    }
    return data(score, 16 * 1024 * 1024);
}
} // namespace quill
