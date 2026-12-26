// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <memory>
#include "engraving/iengravingconfiguration.h"
#include "io/ifilesystem.h"
#include <fstream>
#include <map>
#include <stdexcept>
namespace quill::studio
{
// The desktop module reads Qt settings, locale and UI colors. Printing uses
// an immutable A4 configuration. No user settings, image or file access.
using namespace mu::engraving;
class PrintConfiguration final : public IEngravingConfiguration
{
    DebuggingOptions debugging;
    Color selection{0, 130, 122};

  public:
    muse::io::path_t appDataPath() const override { return {}; }
    muse::io::path_t defaultStyleFilePath() const override { return {}; }
    void setDefaultStyleFilePath(const muse::io::path_t &) override {}
    muse::async::Channel<muse::io::path_t> defaultStyleFilePathChanged() const override { return {}; }
    muse::io::path_t partStyleFilePath() const override { return {}; }
    void setPartStyleFilePath(const muse::io::path_t &) override {}
    muse::async::Channel<muse::io::path_t> partStyleFilePathChanged() const override { return {}; }
    SizeF defaultPageSize() const override { return {8.27, 11.69}; }
    bool canLayoutIcons() const override { return false; }
    String iconsFontFamily() const override { return {}; }
    Color defaultColor() const override { return Color::BLACK; }
    Color scoreInversionColor() const override { return Color::WHITE; }
    Color lassoColor() const override { return Color::BLACK; }
    Color warningColor() const override { return Color::BLACK; }
    Color warningSelectedColor() const override { return Color::BLACK; }
    Color criticalColor() const override { return Color::BLACK; }
    Color criticalBackgroundColor() const override { return Color::BLACK; }
    Color criticalSelectedColor() const override { return Color::BLACK; }
    Color thumbnailBackgroundColor() const override { return Color::WHITE; }
    Color noteBackgroundColor() const override { return Color::WHITE; }
    Color fontPrimaryColor() const override { return Color::BLACK; }
    Color voiceColor(voice_idx_t) const override { return selection; }
    double guiScaling() const override { return 1.0; }
    Color selectionColor(voice_idx_t, bool, bool) const override { return selection; }
    void setSelectionColor(voice_idx_t, Color color) override { selection = color; }
    muse::async::Channel<voice_idx_t, Color> selectionColorChanged() const override { return {}; }
    bool dynamicsApplyToAllVoices() const override { return true; }
    void setDynamicsApplyToAllVoices(bool) override {}
    muse::async::Channel<bool> dynamicsApplyToAllVoicesChanged() const override { return {}; }
    bool autoUpdateFretboardDiagrams() const override { return false; }
    void setAutoUpdateFretboardDiagrams(bool) override {}
    muse::async::Channel<bool> autoUpdateFretboardDiagramsChanged() const override { return {}; }
    Color formattingColor() const override { return Color::BLACK; }
    muse::async::Channel<Color> formattingColorChanged() const override { return {}; }
    Color invisibleColor() const override { return Color::BLACK; }
    muse::async::Channel<Color> invisibleColorChanged() const override { return {}; }
    Color unlinkedColor() const override { return Color::BLACK; }
    muse::async::Channel<Color> unlinkedColorChanged() const override { return {}; }
    Color frameColor() const override { return Color::BLACK; }
    muse::async::Channel<Color> frameColorChanged() const override { return {}; }
    Color scoreGreyColor() const override { return Color::BLACK; }
    Color highlightSelectionColor(voice_idx_t) const override { return selection; }
    const DebuggingOptions &debuggingOptions() const override { return debugging; }
    void setDebuggingOptions(const DebuggingOptions &options) override { debugging = options; }
    muse::async::Notification debuggingOptionsChanged() const override { return {}; }
    bool isAccessibleEnabled() const override { return false; }
    bool doNotSaveEIDsForBackCompat() const override { return false; }
    void setDoNotSaveEIDsForBackCompat(bool) override {}
    bool allowReadingImagesFromOutsideMscz() const override { return false; }
    bool guitarProImportExperimental() const override { return false; }
    bool negativeFretsAllowed() const override { return false; }
    void setGuitarProMultivoiceEnabled(bool) override {}
    bool guitarProMultivoiceEnabled() const override { return false; }
    bool minDistanceForPartialSkylineCalculated() const override { return false; }
    bool specificSlursLayoutWorkaround() const override { return false; }
    bool preferSameStringForTranspose() const override { return false; }
    void setPreferSameStringForTranspose(bool) override {}
    int maxScaledImageDim() const override { return 4096; }
    void setMaxScaledImageDim(int) override {}
};

// Resolve a closed set of Qt resource names from the bundle. Document paths
// cannot address the host filesystem. The actual score uses an in-memory buffer.
using namespace muse;
using namespace muse::io;
class Resources final : public IFileSystem
{
    std::map<path_t, ByteArray> files;
    static Ret denied() { return make_ret(Ret::Code::NotSupported); }

  public:
    explicit Resources(const std::string &dir)
    {
        auto add = [&](const char *key, const char *filename) {
            std::ifstream file(dir + "/" + filename, std::ios::binary);
            if (!file)
                throw std::runtime_error(std::string("Missing Studio resource ") + filename);
            std::string data{std::istreambuf_iterator<char>(file), {}};
            files.emplace(path_t(key), ByteArray(data.data(), data.size()));
        };
        add(":/fonts/smufl/glyphnames.json", "glyphnames.json");
        add(":/fonts/leland/metadata.json", "leland_metadata.json");
        add(":/fonts/bravura/metadata.json", "bravura_metadata.json");
        add(":/fonts/fonts_tablature.xml", "fonts_tablature.xml");
        add(":/fonts/fonts_figuredbass.xml", "fonts_figuredbass.xml");
        add(":/engraving/styles/chords_std.xml", "chords_std.xml");
        add(":/engraving/styles/chords.xml", "chords.xml");
        add(":/engraving/styles/stdchords.xml", "stdchords.xml");
    }
    Ret exists(const path_t &p) const override { return files.count(p) ? make_ok() : denied(); }
    EntryType entryType(const path_t &p) const override
    {
        return files.count(p) ? EntryType::File : EntryType::Undefined;
    }
    RetVal<uint64_t> fileSize(const path_t &p) const override
    {
        return files.count(p) ? RetVal<uint64_t>::make_ok(files.at(p).size()) : RetVal<uint64_t>(denied());
    }
    RetVal<ByteArray> readFile(const path_t &p) const override
    {
        return files.count(p) ? RetVal<ByteArray>::make_ok(files.at(p)) : RetVal<ByteArray>(denied());
    }
    Ret readFile(const path_t &p, ByteArray &data) const override
    {
        if (!files.count(p))
            return denied();
        data = files.at(p);
        return make_ok();
    }
    Ret remove(const path_t &, bool) override { return denied(); }
    Ret clear(const path_t &) override { return denied(); }
    Ret copy(const path_t &, const path_t &, bool) override { return denied(); }
    Ret move(const path_t &, const path_t &, bool) override { return denied(); }
    Ret makePath(const path_t &) const override { return denied(); }
    Ret makeLink(const path_t &, const path_t &) const override { return denied(); }
    RetVal<paths_t> scanFiles(const path_t &, const std::vector<std::string> &, ScanMode) const override
    {
        return denied();
    }
    void setAttribute(const path_t &, Attribute) const override {}
    bool setPermissionsAllowedForAll(const path_t &) const override { return false; }
    Ret writeFile(const path_t &, const ByteArray &) override { return denied(); }
    RetVal<StreamId> openStream(const path_t &, OpenMode) override { return denied(); }
    Ret writeToStream(StreamId, const ByteArray &, uint64_t) override { return denied(); }
    Ret closeStream(StreamId) override { return denied(); }
    path_t canonicalFilePath(const path_t &p) const override { return p; }
    path_t absolutePath(const path_t &p) const override { return p; }
    path_t absoluteFilePath(const path_t &p) const override { return p; }
    DateTime birthTime(const path_t &) const override { return {}; }
    DateTime lastModified(const path_t &) const override { return {}; }
    Ret isWritable(const path_t &) const override { return denied(); }
};
} // namespace quill::studio
