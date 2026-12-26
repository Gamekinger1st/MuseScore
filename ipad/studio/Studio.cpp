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
#include "engraving/dom/measure.h"
#include "engraving/dom/page.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/system.h"
#include <cmath>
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

std::string printScore(const quill::Score &draft, PageLocator *locator)
{
    if (!renderer)
        throw std::runtime_error("Studio renderer unavailable");
    auto bytes = draft.mscz();
    muse::io::Buffer buffer(reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size());
    MscReader::Params params;
    params.device = &buffer;
    MscReader reader(params);
    auto project = EngravingProject::create(nullptr);
    project->setFileInfoProvider(std::make_shared<LocalFileInfoProvider>("score.mscz"));
    if (!reader.open() || !project->loadMscz(reader, nullptr, false))
        throw std::runtime_error("Could not load Studio print document");
    reader.close();
    if (!project->setupMasterScore(false))
        throw std::runtime_error("Score could not be laid out");
    auto score = project->masterScore();
    auto size = renderer->pageSizeInch(score);
    auto pdf =
        vectorPdf(*fonts, size, score->pages().size(), [&](size_t i, const IPaintProviderPtr &provider) {
            muse::draw::Painter painter(provider, "Quillstand");
            rendering::IScoreRenderer::ScorePaintOptions opt;
            opt.fromPage = opt.toPage = static_cast<int>(i);
            opt.isPrinting = true;
            opt.isSetViewport = false;
            opt.printPageBackground = false;
            renderer->paintScore(&painter, score, opt);
        });
    if (locator) {
        *locator = [project, ticks = draft.ticks(), bars = draft.bars(),
                    staves = draft.staves.size()](size_t pageNumber, double x, double y, Position &result) {
            const auto *master = project->masterScore();
            if (pageNumber >= master->pages().size() || !std::isfinite(x) || !std::isfinite(y))
                return false;
            auto *page = master->pages()[pageNumber];
            constexpr double scale = mu::engraving::DPI / 72.0;
            PointF point(x * scale, page->height() - y * scale);
            if (!page->ldata()->bbox().contains(point))
                return false;
            staff_idx_t staff = 0;
            Segment *segment = nullptr;
            auto *measure =
                master->pos2measure(page->canvasPos() + point, &staff, nullptr, &segment, nullptr);
            if (!measure || !segment || staff >= staves || measure->system()->page() != page ||
                point.x() < measure->pagePos().x())
                return false;
            const auto *system = measure->system();
            double top = system->staffYpage(staff);
            double height = system->staff(staff)->bbox().height();
            if (point.y() < top - measure->spatium() * 2 || point.y() > top + height + measure->spatium() * 2)
                return false;
            int bar = measure->tick().ticks() / ticks;
            int tick = segment->rtick().ticks();
            if (bar < 0 || bar >= bars || tick < 0 || tick >= ticks || tick % grid)
                return false;
            result = {static_cast<int>(staff), bar, 0, tick};
            return true;
        };
    }
    return pdf;
}
} // namespace quill
