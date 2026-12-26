// SPDX-License-Identifier: GPL-3.0-only
#include "Studio.h"
#include "Score.h"
#include "Platform.h"
#include "Fonts.h"
#include "engraving/engravingmodule.h"
#include "engraving/engravingproject.h"
#include "engraving/internal/engravingfontsprovider.h"
#include "engraving/infrastructure/localfileinfoprovider.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/stafftype.h"
#include "engraving/style/defaultstyle.h"
#include "engraving/rendering/iscorerenderer.h"
#include "io/buffer.h"
#include "Pdf.h"
#include "draw/painter.h"

namespace quill
{
namespace
{
using namespace mu::engraving;
using namespace studio;
std::shared_ptr<Fonts> fonts;
std::shared_ptr<rendering::IScoreRenderer> renderer;
} // namespace
void initializeStudio(const std::string &dir)
{
    if (renderer)
        return;
    auto registry = muse::modularity::globalIoc();
    fonts = std::make_shared<Fonts>(dir);
    auto resources = std::make_shared<Resources>(dir);
    auto config = std::make_shared<PrintConfiguration>();
    auto music = std::make_shared<EngravingFontsProvider>(nullptr);
    registry->registerExport<muse::io::IFileSystem>("ipad", resources);
    registry->registerExport<IFontProvider>("ipad", fonts);
    registry->registerExport<IEngravingConfiguration>("ipad", config);
    registry->registerExport<IEngravingFontsProvider>("ipad", music);
    static EngravingModule module;
    module.registerExports();
    music->addInternalFont("Leland", "Leland", ":/fonts/leland/Leland.otf");
    music->addInternalFont("Bravura", "Bravura", ":/fonts/bravura/Bravura.otf");
    music->setFallbackFont("Bravura");
    if (!Smufl::init())
        throw std::runtime_error("Missing SMuFL table");
    music->loadAllFonts();
    DefaultStyle::instance()->init({}, {}, config->defaultPageSize());
    StaffType::initStaffTypes(config->defaultColor());
    module.onInit(muse::IApplication::RunMode::ConsoleApp);
    renderer = registry->resolve<rendering::IScoreRenderer>("ipad");
    if (!renderer)
        throw std::runtime_error("Studio renderer unavailable");
}

std::string printScore(const quill::Score &draft)
{
    if (!renderer)
        throw std::runtime_error("Studio renderer unavailable");
    auto bytes = draft.mscz();
    muse::io::Buffer buffer(reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size());
    MscReader::Params params;
    params.device = &buffer;
    MscReader reader(params);
    auto project = EngravingProject::create(DefaultStyle::baseStyle(), nullptr);
    project->setFileInfoProvider(std::make_shared<LocalFileInfoProvider>("score.mscz"));
    if (!reader.open() || !project->loadMscz(reader, nullptr, false))
        throw std::runtime_error("Could not load Studio print document");
    reader.close();
    if (!project->setupMasterScore(false))
        throw std::runtime_error("Score could not be laid out");
    auto score = project->masterScore();
    auto size = renderer->pageSizeInch(score);
    return vectorPdf(*fonts, size, score->pages().size(), [&](size_t i, const IPaintProviderPtr &provider) {
        muse::draw::Painter painter(provider, "Quillstand");
        rendering::IScoreRenderer::ScorePaintOptions opt;
        opt.fromPage = opt.toPage = static_cast<int>(i);
        opt.isPrinting = true;
        opt.isSetViewport = false;
        opt.printPageBackground = false;
        renderer->paintScore(&painter, score, opt);
    });
}
} // namespace quill
