#include "PixelFxDialog.h"

#include "QtBridge.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScreen>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <filesystem>
#include <iterator>

namespace acestudio::ui {

namespace fx = ::acestudio::pixelfx;

PixelFxDialog::PixelFxDialog(OpenFn open, QWidget* parent) : QDialog(parent), m_open(std::move(open)) {
    setWindowTitle(tr("Effect Generator"));
    auto* root = new QVBoxLayout(this);
    auto* intro = new QLabel(tr("Pixel effects made by code, not by an AI model: particles are moved, snapped to whole pixels, coloured "
                                "from a six-colour ramp and faded by dropping pixels. The same seed always gives the same animation."),
                             this);
    intro->setWordWrap(true);
    intro->setProperty("role", "muted");
    root->addWidget(intro);
    auto* row = new QHBoxLayout;
    root->addLayout(row, 1);

    auto* left = new QVBoxLayout;
    row->addLayout(left);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search effects…"));
    m_search->setClearButtonEnabled(true);
    m_search->setAccessibleName(tr("Search effects"));
    m_search->setMaximumWidth(280);
    left->addWidget(m_search);
    m_tree = new QTreeWidget(this);
    m_tree->setAccessibleName(tr("Effects"));
    m_tree->setHeaderHidden(true);
    m_tree->setMinimumWidth(220);
    m_tree->setMaximumWidth(280);
    QTreeWidgetItem* group = nullptr;
    QTreeWidgetItem* first = nullptr;
    for (const fx::Info& i : fx::catalog()) {
        if (!group || group->text(0) != qs(i.category)) {
            group = new QTreeWidgetItem(m_tree, {qs(i.category)});
            group->setFlags(Qt::ItemIsEnabled);
            group->setExpanded(true);
        }
        auto* item = new QTreeWidgetItem(group, {qs(i.name)});
        item->setData(0, Qt::UserRole, qs(i.id));
        item->setToolTip(0, qs(i.description));
        if (!first) first = item;
    }
    left->addWidget(m_tree, 1);
    connect(m_search, &QLineEdit::textChanged, this, &PixelFxDialog::filter);

    auto* right = new QVBoxLayout;
    row->addLayout(right, 1);
    m_preview = new QLabel(this);
    // At the least a 256 px effect at 1x and a 128 px one at 2x. The dialog
    // opens as high as the screen lets it (below), which on the test PC gives
    // a 128 px effect its 3x. A minimum of 400 px, with one option to a row,
    // made the dialog 919 px high there, on a screen with 816 px.
    m_preview->setMinimumSize(400, 320);
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setProperty("card", true);
    m_preview->setAccessibleName(tr("Effect preview"));
    right->addWidget(m_preview, 1);
    // Pause, step through the frames, and judge the effect on the kind of
    // background the game has.
    auto* transport = new QHBoxLayout;
    m_playButton = new QPushButton(tr("Pause"), this);
    m_playButton->setAccessibleName(tr("Play or pause the preview"));
    m_playButton->setToolTip(tr("Pause the preview to look at one frame; drag the slider to step through the frames."));
    transport->addWidget(m_playButton);
    m_scrub = new QSlider(Qt::Horizontal, this);
    m_scrub->setAccessibleName(tr("Frame"));
    m_scrub->setPageStep(1);
    m_scrub->setToolTip(tr("The frame shown. Dragging pauses the preview."));
    transport->addWidget(m_scrub, 1);
    m_frameLabel = new QLabel(this);
    m_frameLabel->setMinimumWidth(56);
    transport->addWidget(m_frameLabel);
    auto* backdropLabel = new QLabel(tr("&Backdrop:"), this);
    m_backdrop = new QComboBox(this);
    m_backdrop->setAccessibleName(tr("Preview backdrop"));
    m_backdrop->addItem(tr("Dark"), 0);
    m_backdrop->addItem(tr("Light"), 1);
    m_backdrop->addItem(tr("Grey"), 2);
    m_backdrop->addItem(tr("Checkerboard"), 3);
    m_backdrop->setToolTip(tr("Only the preview changes: the effect itself always has a transparent background."));
    backdropLabel->setBuddy(m_backdrop);
    transport->addWidget(backdropLabel);
    transport->addWidget(m_backdrop);
    right->addLayout(transport);
    m_info = new QLabel(this);
    m_info->setWordWrap(true);
    m_info->setProperty("role", "muted");
    right->addWidget(m_info);

    // Two options to a row, so that the dialog fits a laptop screen.
    auto* grid = new QGridLayout;
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    right->addLayout(grid);
    const auto put = [this, grid](int gridRow, int column, const QString& text, QWidget* field) {
        auto* label = new QLabel(text, this);
        label->setBuddy(field);
        grid->addWidget(label, gridRow, column);
        grid->addWidget(field, gridRow, column + 1);
    };
    m_size = new QSpinBox(this);
    m_size->setRange(16, 256);
    m_size->setSuffix(tr(" px"));
    m_size->setAccessibleName(tr("Canvas size"));
    m_size->setToolTip(tr("The canvas is square. A bigger canvas has more detail and more particles, not bigger pixels."));
    put(0, 0, tr("&Size:"), m_size);
    m_frames = new QSpinBox(this);
    m_frames->setRange(4, 120);
    m_frames->setAccessibleName(tr("Length in frames"));
    put(0, 2, tr("&Frames:"), m_frames);
    m_fps = new QSpinBox(this);
    m_fps->setRange(4, 60);
    m_fps->setSuffix(tr(" fps"));
    m_fps->setAccessibleName(tr("Frames per second"));
    put(1, 0, tr("Spee&d:"), m_fps);
    m_palette = new QComboBox(this);
    m_palette->setAccessibleName(tr("Colours"));
    m_palette->addItem(tr("The effect's own colours"), QString());
    for (const std::string& name : fx::paletteNames()) {
        // A swatch of the ramp, dark to light.
        const std::vector<Rgba8> ramp = fx::paletteRamp(name);
        QPixmap swatch(static_cast<int>(ramp.size()) * 8, 12);
        QPainter painter(&swatch);
        for (std::size_t k = 0; k < ramp.size(); ++k)
            painter.fillRect(static_cast<int>(k) * 8, 0, 8, 12, QColor(ramp[k].r, ramp[k].g, ramp[k].b));
        painter.end();
        QString label = qs(name);
        label[0] = label[0].toUpper();
        m_palette->addItem(QIcon(swatch), label, qs(name));
    }
    m_palette->setIconSize(QSize(48, 12));
    put(2, 0, tr("&Colours:"), m_palette);
    m_glow = new QComboBox(this);
    m_glow->setAccessibleName(tr("Glow"));
    m_glow->addItem(tr("Dithered (pixel art: no see-through pixels)"), static_cast<int>(fx::Glow::Dither));
    m_glow->addItem(tr("Soft (see-through, for engines that blend)"), static_cast<int>(fx::Glow::Soft));
    m_glow->addItem(tr("None"), static_cast<int>(fx::Glow::None));
    put(2, 2, tr("&Glow:"), m_glow);
    m_mirror = new QCheckBox(tr("&Mirror (face left)"), this);
    m_mirror->setToolTip(tr("Effects that travel (fireball, laser beam, stab ...) point right. Tick to flip them."));
    m_outline = new QCheckBox(tr("Dark &outline"), this);
    m_outline->setToolTip(tr("Draws a dark line around solid shapes so light effects (slash, snow, lightning) read on a light "
                             "background. Single sparks and the glow are left alone. Adds one colour."));
    m_reverse = new QCheckBox(tr("Play bac&kwards"), this);
    m_reverse->setToolTip(tr("Reverses the frames: a burst gathers into a point, smoke is drawn in. A one-shot then starts empty "
                             "and ends on its fullest frame."));
    auto* ticks = new QHBoxLayout;
    ticks->addWidget(m_mirror);
    ticks->addWidget(m_outline);
    ticks->addWidget(m_reverse);
    ticks->addStretch();
    grid->addLayout(ticks, 4, 0, 1, 4);
    m_layer = new QComboBox(this);
    m_layer->setAccessibleName(tr("Effect drawn on top"));
    m_layer->addItem(tr("Nothing"), QString());
    for (const fx::Info& i : fx::catalog()) m_layer->addItem(tr("%1: %2").arg(qs(i.category), qs(i.name)), qs(i.id));
    m_layer->setMaxVisibleItems(18);
    m_layer->setToolTip(tr("Draws a second effect over this one on the same canvas, for example a shockwave over an explosion or a "
                           "hit spark over a slash. It takes this effect's size, length and speed."));
    put(3, 0, tr("On to&p of it:"), m_layer);
    m_angle = new QComboBox(this);
    m_angle->setAccessibleName(tr("Turn"));
    m_angle->addItem(tr("As drawn"), 0);
    m_angle->addItem(tr("Quarter turn right"), 90);
    m_angle->addItem(tr("Half turn"), 180);
    m_angle->addItem(tr("Quarter turn left"), 270);
    m_angle->setToolTip(tr("Turns the whole effect in quarter turns, after mirroring. A quarter turn moves pixels without "
                           "changing them, so an effect that points right can point down (quarter turn right) or up (quarter turn left) with the same quality."));
    put(3, 2, tr("&Turn:"), m_angle);
    auto* seedRow = new QHBoxLayout;
    m_seed = new QSpinBox(this);
    m_seed->setRange(0, 999999);
    m_seed->setValue(1);
    m_seed->setAccessibleName(tr("Seed"));
    m_seed->setToolTip(tr("The particle pattern. The same seed gives the same animation."));
    auto* shuffle = new QPushButton(tr("&New Variation"), this);
    connect(shuffle, &QPushButton::clicked, this, [this] { m_seed->setValue(static_cast<int>(QRandomGenerator::global()->bounded(1000000))); });
    seedRow->addWidget(m_seed);
    seedRow->addWidget(shuffle);
    seedRow->addStretch();
    // Without a buddy Qt shows the "&" literally ("S&eed:" on the test PC).
    auto* seedLabel = new QLabel(tr("S&eed:"), this);
    seedLabel->setBuddy(m_seed);
    grid->addWidget(seedLabel, 1, 2);
    grid->addLayout(seedRow, 1, 3);
    // Tab follows the rows as they are read.
    QWidget* const tabStops[] = {m_size, m_frames, m_fps, m_seed, shuffle, m_palette, m_glow, m_layer, m_angle, m_mirror, m_outline, m_reverse};
    for (std::size_t k = 1; k < std::size(tabStops); ++k) setTabOrder(tabStops[k - 1], tabStops[k]);

    auto* buttons = new QDialogButtonBox(this);
    m_openButton = buttons->addButton(tr("Open as Animation"), QDialogButtonBox::AcceptRole);
    m_exportButton = buttons->addButton(tr("E&xport…"), QDialogButtonBox::ActionRole);
    m_exportButton->setToolTip(tr("Save a strip PNG, a GIF and the frame data (JSON) into a folder."));
    connect(m_exportButton, &QPushButton::clicked, this, &PixelFxDialog::exportFiles);
    buttons->addButton(QDialogButtonBox::Close);
    connect(m_openButton, &QPushButton::clicked, this, &PixelFxDialog::openDocument);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);

    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &PixelFxDialog::nextFrame);
    // Typing in a spin box renders once it settles, not on every digit.
    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(80);
    connect(m_debounce, &QTimer::timeout, this, &PixelFxDialog::rebuild);
    auto later = [this] {
        if (!m_loading) m_debounce->start();
    };
    connect(m_tree, &QTreeWidget::currentItemChanged, this, &PixelFxDialog::effectChanged);
    for (QSpinBox* s : {m_size, m_frames, m_fps, m_seed}) connect(s, &QSpinBox::valueChanged, this, later);
    connect(m_palette, &QComboBox::currentIndexChanged, this, later);
    connect(m_glow, &QComboBox::currentIndexChanged, this, later);
    connect(m_mirror, &QCheckBox::toggled, this, later);
    connect(m_outline, &QCheckBox::toggled, this, later);
    connect(m_reverse, &QCheckBox::toggled, this, later);
    connect(m_angle, &QComboBox::currentIndexChanged, this, later);
    connect(m_layer, &QComboBox::currentIndexChanged, this, later);
    connect(m_playButton, &QPushButton::clicked, this, [this] { setPlaying(!m_playing); });
    connect(m_scrub, &QSlider::valueChanged, this, [this](int value) {
        if (value == m_frame) return;   // set by the preview itself
        m_frame = value;
        setPlaying(false);
        drawFrame();
    });
    connect(m_backdrop, &QComboBox::currentIndexChanged, this, [this] { drawFrame(); });
    if (first) m_tree->setCurrentItem(first);
    // As large as is comfortable, and never larger than the screen it opens on.
    QSize wanted(980, 760);
    if (const QScreen* onScreen = parent ? parent->screen() : QGuiApplication::primaryScreen())
        wanted = wanted.boundedTo(onScreen->availableGeometry().size() - QSize(32, 64));   // the frame and the title bar
    resize(wanted);
}

QString PixelFxDialog::currentId() const {
    const QTreeWidgetItem* item = m_tree->currentItem();
    return item ? item->data(0, Qt::UserRole).toString() : QString();
}

void PixelFxDialog::effectChanged() {
    const fx::Info* info = fx::find(currentId().toStdString());
    m_openButton->setEnabled(info != nullptr);
    m_exportButton->setEnabled(info != nullptr);
    if (!info) return;   // a category row
    m_loading = true;
    m_size->setValue(info->size);
    m_frames->setValue(info->frames);
    m_fps->setValue(info->fps);
    m_loading = false;
    m_frame = 0;
    rebuild();
}

void PixelFxDialog::rebuild() {
    fx::Options o;
    o.id = currentId().toStdString();
    if (o.id.empty()) return;
    if (const QString top = m_layer->currentData().toString(); !top.isEmpty()) o.id += "+" + top.toStdString();
    o.size = m_size->value();
    o.frames = m_frames->value();
    o.fps = m_fps->value();
    o.seed = static_cast<unsigned>(m_seed->value());
    o.palette = m_palette->currentData().toString().toStdString();
    o.glow = static_cast<fx::Glow>(m_glow->currentData().toInt());
    o.mirror = m_mirror->isChecked();
    o.outline = m_outline->isChecked();
    o.reverse = m_reverse->isChecked();
    o.angle = m_angle->currentData().toInt();
    auto clip = fx::render(o);
    if (!clip) {
        m_timer->stop();
        m_preview->clear();
        m_info->setText(qs(clip.error().message));
        m_openButton->setEnabled(false);
        m_exportButton->setEnabled(false);
        m_clip = {};
        return;
    }
    m_clip = std::move(clip).value();
    m_used = o;
    m_openButton->setEnabled(true);
    m_exportButton->setEnabled(true);
    const double seconds = static_cast<double>(m_clip.info.frames) / m_clip.info.fps;
    m_info->setText(tr("%1 %2 frames of %3 × %3 px, %4 s, %5.")
                        .arg(qs(m_clip.info.description))
                        .arg(m_clip.info.frames)
                        .arg(m_clip.info.size)
                        .arg(seconds, 0, 'f', 1)
                        .arg(m_clip.info.loops ? tr("a seamless loop") : o.reverse ? tr("plays once, backwards, and ends full") : tr("plays once and ends empty")));
    // Paused: stay on the frame being looked at, so options can be compared on it.
    if (m_playing) m_frame = 0;
    drawFrame();
}

void PixelFxDialog::setPlaying(bool on) {
    m_playing = on;
    m_playButton->setText(on ? tr("Pause") : tr("Play"));
    if (on) drawFrame();   // restarts the frame timer
    else m_timer->stop();
}

void PixelFxDialog::nextFrame() {
    if (m_clip.frames.empty()) return;
    m_frame = (m_frame + 1) % static_cast<int>(m_clip.frames.size());
    drawFrame();
}

void PixelFxDialog::drawFrame() {
    if (m_clip.frames.empty()) return;
    const int count = static_cast<int>(m_clip.frames.size());
    m_frame = std::clamp(m_frame, 0, count - 1);
    const Image& f = m_clip.frames[static_cast<std::size_t>(m_frame)];
    const int room = std::max(1, std::min(m_preview->width(), m_preview->height()) - 8);
    const int scale = room / std::max(1, f.width());
    // Whole pixels when it fits; an effect larger than the preview is shrunk to fit.
    const QImage q = scale >= 1 ? toQImage(f).scaled(f.width() * scale, f.height() * scale, Qt::KeepAspectRatio, Qt::FastTransformation)
                                : toQImage(f).scaled(room, room, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPixmap pm(q.size());
    QPainter painter(&pm);
    switch (m_backdrop->currentData().toInt()) {
    case 1: painter.fillRect(pm.rect(), QColor(232, 236, 240)); break;
    case 2: painter.fillRect(pm.rect(), QColor(128, 128, 128)); break;
    case 3: {
        const int cell = 8;
        for (int y = 0; y < pm.height(); y += cell)
            for (int x = 0; x < pm.width(); x += cell)
                painter.fillRect(x, y, cell, cell, ((x / cell + y / cell) & 1) ? QColor(160, 160, 160) : QColor(204, 204, 204));
        break;
    }
    default: painter.fillRect(pm.rect(), QColor(22, 20, 34)); break;
    }
    painter.drawImage(0, 0, q);
    painter.end();
    m_preview->setPixmap(pm);
    {
        const QSignalBlocker quiet(m_scrub);   // the preview moves the slider; only the user pauses with it
        m_scrub->setRange(0, count - 1);
        m_scrub->setValue(m_frame);
    }
    m_frameLabel->setText(tr("%1 / %2").arg(m_frame + 1).arg(count));
    if (!m_playing) return;
    const int ms = std::max(10, m_clip.durations[static_cast<std::size_t>(m_frame)]);
    // A one-shot rests for a moment before it replays.
    const bool last = m_frame + 1 == count;
    m_timer->start(last && !m_clip.info.loops ? std::max(ms, 500) : ms);
}

void PixelFxDialog::filter(const QString& text) {
    // Matches the name, the id, the description and the category.
    const QString needle = text.trimmed();
    QTreeWidgetItem* firstMatch = nullptr;
    for (int g = 0; g < m_tree->topLevelItemCount(); ++g) {
        QTreeWidgetItem* group = m_tree->topLevelItem(g);
        const bool groupHit = !needle.isEmpty() && group->text(0).contains(needle, Qt::CaseInsensitive);
        int shown = 0;
        for (int i = 0; i < group->childCount(); ++i) {
            QTreeWidgetItem* item = group->child(i);
            const bool hit = needle.isEmpty() || groupHit || item->text(0).contains(needle, Qt::CaseInsensitive) ||
                             item->data(0, Qt::UserRole).toString().contains(needle, Qt::CaseInsensitive) ||
                             item->toolTip(0).contains(needle, Qt::CaseInsensitive);
            item->setHidden(!hit);
            if (hit) {
                ++shown;
                if (!firstMatch) firstMatch = item;
            }
        }
        group->setHidden(shown == 0);
    }
    // Keep a visible effect selected so the preview follows the search.
    QTreeWidgetItem* current = m_tree->currentItem();
    if (firstMatch && (!current || current->isHidden() || current->childCount() > 0)) m_tree->setCurrentItem(firstMatch);
}

void PixelFxDialog::exportFiles() {
    if (m_debounce->isActive()) {   // an option was just changed: use it
        m_debounce->stop();
        rebuild();
    }
    if (m_clip.frames.empty()) return;
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Export Effect To"), m_lastExportDir);
    if (dir.isEmpty()) return;
    m_lastExportDir = dir;
    const std::filesystem::path folder = std::filesystem::path(dir.toStdWString());
    auto files = fx::writeFiles(m_clip, m_used, folder, false);
    if (!files && files.error().code == ErrorCode::IoError && files.error().message.find("already exists") != std::string::npos) {
        // Never replace a file without asking.
        if (QMessageBox::question(this, tr("Export Effect"), tr("%1 is already in that folder. Replace it and its GIF and JSON?").arg(qs(m_clip.info.id + ".png"))) !=
            QMessageBox::Yes)
            return;
        files = fx::writeFiles(m_clip, m_used, folder, true);
    }
    if (!files) {
        QMessageBox::warning(this, tr("Export Effect"), qs(files.error().message));
        return;
    }
    m_info->setText(tr("Saved %1, .gif and .json in %2.").arg(qs(m_clip.info.id + ".png"), QDir::toNativeSeparators(dir)));
}

void PixelFxDialog::openDocument() {
    if (m_debounce->isActive()) {   // an option was just changed: use it
        m_debounce->stop();
        rebuild();
    }
    if (m_clip.frames.empty() || !m_open) return;
    AnimationTag tag;
    tag.name = m_clip.info.id;
    tag.fromFrame = 0;
    tag.toFrame = static_cast<int>(m_clip.frames.size()) - 1;
    tag.repeat = m_clip.info.loops ? 0 : 1;
    m_open(m_clip.frames, m_clip.durations, {tag}, qs(m_clip.info.id));
    accept();
}

} // namespace acestudio::ui
