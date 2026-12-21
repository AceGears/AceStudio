#include "FramesDialog.h"

#include "QtBridge.h"

#include "acestudio/core/PngCodec.h"
#include "acestudio/core/SpriteMotion.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <map>
#include <mutex>

namespace acestudio::ui {

namespace fr = ::acestudio::frames;

struct FramesDialog::Cache {
    std::mutex m;
    std::map<std::string, Image> pictures;   // by path
};

struct FramesDialog::Outcome {
    bool ok = false;
    std::string error;
    fr::StripResult strip;
    std::vector<std::string> issues;
    std::vector<std::string> sources;
};

namespace {

// A document's name as it fits on a button.
QString shortName(const QString& name) {
    if (name.size() <= 28) return name;
    return name.left(27) + QStringLiteral("…");
}

// The Cell box's choices.
constexpr int kCellSmallest = 0, kCellAsDocument = 1, kCellSet = 2;

} // namespace

FramesDialog::FramesDialog(OpenFn open, AddFn addTo, Target target, QWidget* parent)
    : QDialog(parent), m_open(std::move(open)), m_addTo(std::move(addTo)), m_target(std::move(target)), m_cache(std::make_shared<Cache>()) {
    setWindowTitle(tr("Frames from Pictures"));
    auto* root = new QVBoxLayout(this);
    auto* intro = new QLabel(tr("Pictures as the AI model draws them, one figure each on a plain background, become one strip: every "
                                "picture is cut off its background, all are brought to one size, the feet stand on one line and the head "
                                "stays in one place. No AI model is used. Add the pictures in the order they play."),
                             this);
    intro->setWordWrap(true);
    intro->setProperty("role", "muted");
    root->addWidget(intro);
    auto* row = new QHBoxLayout;
    root->addLayout(row, 1);

    auto* left = new QVBoxLayout;
    row->addLayout(left);
    m_list = new QListWidget(this);
    m_list->setAccessibleName(tr("Pictures, in play order"));
    m_list->setMinimumWidth(220);
    m_list->setMaximumWidth(300);
    left->addWidget(m_list, 1);
    m_add = new QPushButton(tr("&Add Pictures…"), this);
    m_add->setToolTip(tr("PNG pictures with one figure each on a plain background of one colour."));
    left->addWidget(m_add);
    auto* order = new QHBoxLayout;
    m_up = new QPushButton(tr("Move &Up"), this);
    m_down = new QPushButton(tr("Move &Down"), this);
    m_remove = new QPushButton(tr("&Remove"), this);
    m_remove->setToolTip(tr("Takes the picture out of this list. The file is not touched."));
    order->addWidget(m_up);
    order->addWidget(m_down);
    order->addWidget(m_remove);
    left->addLayout(order);

    auto* right = new QVBoxLayout;
    row->addLayout(right, 1);
    m_preview = new QLabel(this);
    // The least that the options below leave on a 1366 x 768 screen (the UI audit measures it):
    // a row of options more took 40 px of it. The dialog opens larger where the screen allows.
    m_preview->setMinimumSize(360, 180);
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setProperty("card", true);
    m_preview->setAccessibleName(tr("Strip preview"));
    right->addWidget(m_preview, 1);
    auto* transport = new QHBoxLayout;
    m_playButton = new QPushButton(tr("Pause"), this);
    m_playButton->setAccessibleName(tr("Play or pause the preview"));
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
    m_backdrop->setToolTip(tr("Only the preview changes: the strip always has a transparent background."));
    backdropLabel->setBuddy(m_backdrop);
    transport->addWidget(backdropLabel);
    transport->addWidget(m_backdrop);
    right->addLayout(transport);
    m_info = new QLabel(this);
    m_info->setWordWrap(true);
    m_info->setProperty("role", "muted");
    m_info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_info->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    // Four lines and no more: what the cut found can be long, and a text that
    // grows must not push the buttons off the screen.
    auto* infoArea = new QScrollArea(this);
    infoArea->setWidget(m_info);
    infoArea->setWidgetResizable(true);
    infoArea->setFrameShape(QFrame::NoFrame);
    infoArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    infoArea->setFixedHeight(fontMetrics().lineSpacing() * 4 + 6);
    infoArea->setAccessibleName(tr("What the cut found"));
    infoArea->setStyleSheet(QStringLiteral("QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; }"));
    right->addWidget(infoArea);

    // Two fields to a row: eleven rows of one field each made the dialog
    // taller than a laptop screen.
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
    m_height = new QSpinBox(this);
    m_height->setRange(0, 1024);
    m_height->setValue(64);
    m_height->setSuffix(tr(" px"));
    m_height->setSpecialValueText(tr("As drawn"));
    m_height->setAccessibleName(tr("Figure height"));
    m_height->setToolTip(tr("How tall the figure is in the strip. Pictures are only reduced, never enlarged."));
    put(0, 0, tr("Figure &height:"), m_height);
    m_cell = new QComboBox(this);
    m_cell->setAccessibleName(tr("Cell size"));
    m_cell->addItem(tr("The smallest that holds every frame"), kCellSmallest);
    if (m_target.width > 0)
        m_cell->addItem(tr("As “%1” (%2 × %3 px)").arg(shortName(m_target.name), QString::number(m_target.width), QString::number(m_target.height)),
                        kCellAsDocument);
    m_cell->addItem(tr("Set here"), kCellSet);
    m_cell->setToolTip(tr("The size of one frame. Strips that go into one document need one cell: set one that holds the widest "
                          "motion for the first strip, and choose the open document's for the next."));
    m_cellWidth = new QSpinBox(this);
    m_cellWidth->setRange(1, 2048);
    m_cellWidth->setValue(64);
    m_cellWidth->setSuffix(tr(" px"));
    m_cellWidth->setAccessibleName(tr("Cell width"));
    m_cellHeight = new QSpinBox(this);
    m_cellHeight->setRange(1, 2048);
    m_cellHeight->setValue(64);
    m_cellHeight->setSuffix(tr(" px"));
    m_cellHeight->setAccessibleName(tr("Cell height"));
    m_cellWidth->setEnabled(false);
    m_cellHeight->setEnabled(false);
    auto* cellRow = new QHBoxLayout;
    cellRow->addWidget(m_cell, 1);
    cellRow->addWidget(m_cellWidth);
    cellRow->addWidget(new QLabel(QStringLiteral("×"), this));
    cellRow->addWidget(m_cellHeight);
    auto* cellLabel = new QLabel(tr("C&ell:"), this);
    cellLabel->setBuddy(m_cell);
    grid->addWidget(cellLabel, 1, 0);
    grid->addLayout(cellRow, 1, 1, 1, 3);
    m_anchor = new QComboBox(this);
    m_anchor->setAccessibleName(tr("What stays in place"));
    m_anchor->addItem(tr("The head (a walk, an idle)"), 0);
    m_anchor->addItem(tr("The middle of the figure (a run, which leans)"), 1);
    put(2, 0, tr("&Keep in place:"), m_anchor);
    m_motion = new QComboBox(this);
    m_motion->setAccessibleName(tr("Motion"));
    m_motion->addItem(tr("Not checked as a motion"), QString());
    m_motion->addItem(tr("Walk"), QStringLiteral("walk"));
    m_motion->addItem(tr("Run"), QStringLiteral("run"));
    m_motion->addItem(tr("Sprint"), QStringLiteral("sprint"));
    m_motion->addItem(tr("Idle"), QStringLiteral("idle"));
    m_motion->setToolTip(tr("A walk or a run is checked for legs that do not step."));
    put(2, 2, tr("&Motion:"), m_motion);
    m_ms = new QSpinBox(this);
    m_ms->setRange(10, 2000);
    m_ms->setValue(100);
    m_ms->setSuffix(tr(" ms"));
    m_ms->setAccessibleName(tr("Frame time"));
    put(0, 2, tr("Frame &time:"), m_ms);
    m_key = new QCheckBox(tr("The background is a colour the figure does not use"), this);
    m_key->setToolTip(tr("Cuts the background's colour out everywhere, also between an arm and the body. Leave it off on a black "
                         "background: a black shirt is the same colour as a gap."));
    grid->addWidget(m_key, 4, 0, 1, 2);
    m_shadow = new QCheckBox(tr("Remove a shadow drawn under the figure"), this);
    m_shadow->setToolTip(tr("A shadow drawn onto the background is a darker shade of the background's colour. It is left in "
                            "unless this is ticked; the text above says when one was found."));
    grid->addWidget(m_shadow, 4, 2, 1, 2);
    m_tolerance = new QSpinBox(this);
    m_tolerance->setRange(0, 255);
    m_tolerance->setSpecialValueText(tr("Measured"));
    m_tolerance->setAccessibleName(tr("Background tolerance"));
    m_tolerance->setToolTip(tr("How far a colour may be from the background's and still be cut away. Measured keeps outlines that are "
                               "close to the background colour."));
    put(3, 0, tr("T&olerance:"), m_tolerance);
    m_colors = new QSpinBox(this);
    m_colors->setRange(0, 256);
    m_colors->setSpecialValueText(tr("All colours"));
    m_colors->setAccessibleName(tr("Shared palette size"));
    m_colors->setToolTip(tr("Reduces all frames to one shared palette of this many colours."));
    put(3, 2, tr("&Colours:"), m_colors);
    m_mirror = new QCheckBox(tr("Flip every frame left to right"), this);
    grid->addWidget(m_mirror, 5, 2, 1, 2);
    m_name = new QLineEdit(QStringLiteral("frames"), this);
    m_name->setAccessibleName(tr("Name of the strip"));
    m_name->setMaxLength(64);
    put(5, 0, tr("&Name:"), m_name);
    // A walk seen from the front or the back: its two steps mirror each other, which is how
    // the check finds the same leg drawn forward twice, and how the other step can be made.
    m_view = new QComboBox(this);
    m_view->addItem(tr("Found from the head"), static_cast<int>(fr::View::Auto));
    m_view->addItem(tr("The front or the back"), static_cast<int>(fr::View::Front));
    m_view->addItem(tr("The side"), static_cast<int>(fr::View::Side));
    m_view->setToolTip(tr("From where the figure is seen. It decides how a walk's legs are checked: seen from the front or the "
                          "back, the two steps mirror each other. Choose it when the text above says it could not be told."));
    put(6, 0, tr("&Seen from:"), m_view);
    m_mirrorHalf = new QCheckBox(tr("The pictures are one step: add the other as their mirror image"), this);
    m_mirrorHalf->setToolTip(tr("For a walk towards or away from the viewer. Image models draw the same leg forward in both steps; "
                                "add the pictures of one step only and tick this. What the character has on one side only "
                                "changes sides with every step."));
    grid->addWidget(m_mirrorHalf, 6, 2, 1, 2);
    // Tab follows the rows as they are read.
    QWidget* const tabStops[] = {m_height, m_ms, m_cell, m_cellWidth, m_cellHeight, m_anchor, m_motion,
                                 m_tolerance, m_colors, m_key, m_shadow, m_name, m_mirror, m_view, m_mirrorHalf};
    for (std::size_t k = 1; k < std::size(tabStops); ++k) setTabOrder(tabStops[k - 1], tabStops[k]);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_openButton = buttons->addButton(tr("Open as Document"), QDialogButtonBox::AcceptRole);
    m_addToButton = buttons->addButton(m_target.width > 0 ? tr("Add to “%1”").arg(shortName(m_target.name).replace(QStringLiteral("&"), QStringLiteral("&&")))
                                                          : tr("Add to Open Document"),
                                       QDialogButtonBox::ActionRole);
    m_exportButton = buttons->addButton(tr("Export Strip…"), QDialogButtonBox::ActionRole);
    m_exportButton->setToolTip(tr("Saves the strip as a PNG, with a GIF to watch and a JSON file, in a folder you choose."));
    root->addWidget(buttons);

    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &FramesDialog::nextFrame);
    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(150);
    connect(m_debounce, &QTimer::timeout, this, &FramesDialog::start);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_openButton, &QPushButton::clicked, this, &FramesDialog::openDocument);
    connect(m_addToButton, &QPushButton::clicked, this, &FramesDialog::addToDocument);
    connect(m_exportButton, &QPushButton::clicked, this, &FramesDialog::exportStrip);
    connect(m_add, &QPushButton::clicked, this, &FramesDialog::addPictures);
    connect(m_remove, &QPushButton::clicked, this, &FramesDialog::removeSelected);
    connect(m_up, &QPushButton::clicked, this, [this] { moveSelected(-1); });
    connect(m_down, &QPushButton::clicked, this, [this] { moveSelected(1); });
    const auto later = [this] { schedule(); };
    connect(m_height, &QSpinBox::valueChanged, this, later);
    connect(m_cell, &QComboBox::currentIndexChanged, this, [this] {
        const bool set = m_cell->currentData().toInt() == kCellSet;
        if (set && m_strip.cellWidth > 0) {   // start from the cell on screen
            const QSignalBlocker blockWidth(m_cellWidth), blockHeight(m_cellHeight);
            m_cellWidth->setValue(m_strip.cellWidth);
            m_cellHeight->setValue(m_strip.cellHeight);
        }
        m_cellWidth->setEnabled(set);
        m_cellHeight->setEnabled(set);
        schedule();
    });
    connect(m_cellWidth, &QSpinBox::valueChanged, this, later);
    connect(m_cellHeight, &QSpinBox::valueChanged, this, later);
    connect(m_anchor, &QComboBox::currentIndexChanged, this, later);
    connect(m_motion, &QComboBox::currentIndexChanged, this, later);
    connect(m_ms, &QSpinBox::valueChanged, this, later);
    connect(m_key, &QCheckBox::toggled, this, later);
    connect(m_shadow, &QCheckBox::toggled, this, later);
    connect(m_tolerance, &QSpinBox::valueChanged, this, later);
    connect(m_colors, &QSpinBox::valueChanged, this, later);
    connect(m_mirror, &QCheckBox::toggled, this, later);
    connect(m_view, &QComboBox::currentIndexChanged, this, later);
    connect(m_mirrorHalf, &QCheckBox::toggled, this, later);
    connect(m_playButton, &QPushButton::clicked, this, [this] { setPlaying(!m_playing); });
    connect(m_scrub, &QSlider::valueChanged, this, [this](int value) {
        if (value == m_frame) return;   // set by the preview itself
        m_frame = value;
        setPlaying(false);
        drawFrame();
    });
    connect(m_backdrop, &QComboBox::currentIndexChanged, this, [this] { drawFrame(); });
    showStrip();
    // As large as is comfortable, and never larger than the screen it opens on.
    resize(openingSize(parent, QSize(1000, 660)));
}

FramesDialog::~FramesDialog() {
    if (m_thread.joinable()) m_thread.join();
}

QString FramesDialog::stripName() const {
    const QString name = m_name->text().trimmed();
    return name.isEmpty() ? QStringLiteral("frames") : name;
}

std::vector<std::string> FramesDialog::sourceNames() const {
    std::vector<std::string> names;
    for (int i = 0; i < m_list->count(); ++i) names.push_back(m_list->item(i)->data(Qt::UserRole).toString().toStdString());
    return names;
}

void FramesDialog::addPictures() {
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Add Pictures"), m_lastPictureDir, tr("PNG pictures (*.png)"));
    if (files.isEmpty()) return;
    m_lastPictureDir = QFileInfo(files.first()).absolutePath();
    for (const QString& f : files) {
        auto* item = new QListWidgetItem(QFileInfo(f).fileName(), m_list);
        item->setData(Qt::UserRole, f);
        item->setToolTip(QDir::toNativeSeparators(f));
    }
    if (!m_list->currentItem()) m_list->setCurrentRow(0);
    schedule();
}

void FramesDialog::removeSelected() {
    const int row = m_list->currentRow();
    if (row < 0) return;
    delete m_list->takeItem(row);
    schedule();
}

void FramesDialog::moveSelected(int by) {
    const int row = m_list->currentRow(), to = row + by;
    if (row < 0 || to < 0 || to >= m_list->count()) return;
    QListWidgetItem* item = m_list->takeItem(row);
    m_list->insertItem(to, item);
    m_list->setCurrentRow(to);
    schedule();
}

void FramesDialog::schedule() {
    m_debounce->start();
}

void FramesDialog::start() {
    if (m_running) {   // one worker at a time: build again when it is done
        m_again = true;
        return;
    }
    if (m_thread.joinable()) m_thread.join();
    std::vector<std::string> sources = sourceNames();
    if (sources.empty()) {
        m_strip = {};
        m_stripSources.clear();
        showStrip();
        return;
    }
    fr::CutOptions cut;
    cut.tolerance = m_tolerance->value();
    cut.key = m_key->isChecked();
    cut.shadow = m_shadow->isChecked();
    fr::StripOptions strip;
    strip.height = m_height->value();
    switch (m_cell->currentData().toInt()) {
    case kCellAsDocument:
        strip.cellWidth = m_target.width;
        strip.cellHeight = m_target.height;
        break;
    case kCellSet:
        strip.cellWidth = m_cellWidth->value();
        strip.cellHeight = m_cellHeight->value();
        break;
    default:
        break;
    }
    strip.anchor = m_anchor->currentData().toInt() == 1 ? fr::Anchor::Centre : fr::Anchor::Head;
    strip.frameMs = m_ms->value();
    strip.mirror = m_mirror->isChecked();
    strip.view = static_cast<fr::View>(m_view->currentData().toInt());
    strip.mirrorHalf = m_mirrorHalf->isChecked();
    strip.colors = m_colors->value() == 1 ? 2 : m_colors->value();   // a palette holds two colours or more
    const QString motion = m_motion->currentData().toString();
    strip.name = motion.isEmpty() ? std::string("frames") : motion.toStdString();

    m_running = true;
    m_openButton->setEnabled(false);
    m_addToButton->setEnabled(false);
    m_exportButton->setEnabled(false);
    m_info->setText(tr("Cutting and aligning %n picture(s)…", nullptr, static_cast<int>(sources.size())));
    auto outcome = std::make_shared<Outcome>();
    m_outcome = outcome;
    QPointer<FramesDialog> self(this);
    // Reading and cutting eight 1024 px pictures takes about half a second: not on the UI thread.
    m_thread = std::thread([self, outcome, cache = m_cache, sources = std::move(sources), cut, strip] {
        std::vector<Image> pictures;
        for (const std::string& path : sources) {
            Image img;
            {
                std::lock_guard lock(cache->m);
                if (const auto it = cache->pictures.find(path); it != cache->pictures.end()) img = it->second;
            }
            if (img.isNull()) {
                auto read = readPng(toPath(QString::fromStdString(path)));
                if (!read) {
                    outcome->error = read.error().message;
                    break;
                }
                img = std::move(read).value();
                std::lock_guard lock(cache->m);
                cache->pictures[path] = img;
            }
            pictures.push_back(std::move(img));
        }
        if (outcome->error.empty()) {
            auto built = fr::framesToStrip(pictures, cut, strip);
            if (built) {
                outcome->strip = std::move(built).value();
                outcome->issues = motion::checkClip(outcome->strip.clip).issues;
                outcome->ok = true;
            } else {
                outcome->error = built.error().message;
            }
        }
        outcome->sources = sources;
        QMetaObject::invokeMethod(qApp, [self] { if (self) self->finished(); }, Qt::QueuedConnection);
    });
}

void FramesDialog::finished() {
    if (m_thread.joinable()) m_thread.join();
    m_running = false;
    auto outcome = std::move(m_outcome);
    if (m_again) {   // the list or an option changed meanwhile: this result is stale
        m_again = false;
        start();
        return;
    }
    if (!outcome) return;
    if (!outcome->ok) {
        m_strip = {};
        m_stripSources.clear();
        showStrip();
        // The core names its function first: the reader needs only the reason.
        QString why = qs(outcome->error);
        for (const char* prefix : {"framesToStrip: ", "buildStrip: "})
            if (why.startsWith(QLatin1String(prefix))) why.remove(0, static_cast<int>(qstrlen(prefix)));
        // The core counts frames; the list shows file names. Name the picture
        // and select it ("frame 3: no flat background" said little beside a
        // list of names, on the test PC).
        static const QRegularExpression frameNumber(QStringLiteral("^frame (\\d+)\\b"));
        if (const QRegularExpressionMatch found = frameNumber.match(why); found.hasMatch()) {
            const int at = found.captured(1).toInt() - 1;
            if (at >= 0 && at < m_list->count()) {
                why = tr("%1 (picture %2)").arg(m_list->item(at)->text(), QString::number(at + 1)) + why.mid(found.capturedLength());
                m_list->setCurrentRow(at);
            }
        }
        m_info->setText(tr("No strip: %1").arg(why));
        return;
    }
    m_strip = std::move(outcome->strip);
    m_stripSources = std::move(outcome->sources);
    if (m_playing) m_frame = 0;
    showStrip();
    QStringList lines;
    lines << counted(static_cast<qsizetype>(m_strip.clip.frames.size()), tr("1 frame"), tr("%1 frames")) +
                 tr(" of %1 × %2 px; the feet stand on row %3.").arg(m_strip.cellWidth).arg(m_strip.cellHeight).arg(m_strip.groundRow);
    // What is wrong with the motion first: the text has four lines before it scrolls, and on the
    // test PC "the walk limps" lay below them, under a note about the background.
    for (const std::string& issue : outcome->issues) lines << tr("Check: %1").arg(qs(issue));
    for (const std::string& note : m_strip.notes) {
        QString text = qs(note);
        text.replace(QStringLiteral(" (command line: --key)"), tr(" (tick the box below)"));
        text.replace(QStringLiteral(" (command line: --shadow)"), tr(" (tick the box below)"));
        text.replace(QStringLiteral(" (command line: --view front or --view side)"), tr(" (under Seen from, below)"));
        lines << text;
    }
    m_info->setText(lines.join(QLatin1Char('\n')));
}

void FramesDialog::showStrip() {
    const bool has = !m_strip.clip.frames.empty();
    m_openButton->setEnabled(has);
    m_exportButton->setEnabled(has);
    updateAddTo();
    m_playButton->setEnabled(has);
    m_scrub->setEnabled(has);
    if (!has) {
        m_timer->stop();
        m_preview->clear();
        m_preview->setText(tr("Add pictures to see the strip play."));
        m_frameLabel->clear();
        m_info->setText(tr("The pictures need a plain background of one colour. A picture that has none is refused and named."));
        return;
    }
    drawFrame();
}

void FramesDialog::setPlaying(bool on) {
    m_playing = on;
    m_playButton->setText(on ? tr("Pause") : tr("Play"));
    if (on) drawFrame();   // restarts the frame timer
    else m_timer->stop();
}

void FramesDialog::nextFrame() {
    if (m_strip.clip.frames.empty()) return;
    m_frame = (m_frame + 1) % static_cast<int>(m_strip.clip.frames.size());
    drawFrame();
}

void FramesDialog::drawFrame() {
    if (m_strip.clip.frames.empty()) return;
    const int count = static_cast<int>(m_strip.clip.frames.size());
    m_frame = std::clamp(m_frame, 0, count - 1);
    const Image& f = m_strip.clip.frames[static_cast<std::size_t>(m_frame)];
    const int roomW = std::max(1, m_preview->width() - 8), roomH = std::max(1, m_preview->height() - 8);
    const int scale = std::min(roomW / std::max(1, f.width()), roomH / std::max(1, f.height()));
    // Whole pixels when it fits; a cell larger than the preview is shrunk to fit.
    const QImage q = scale >= 1 ? toQImage(f).scaled(f.width() * scale, f.height() * scale, Qt::KeepAspectRatio, Qt::FastTransformation)
                                : toQImage(f).scaled(roomW, roomH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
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
    m_timer->start(std::max(10, m_strip.clip.durations[static_cast<std::size_t>(m_frame)]));
}

void FramesDialog::exportStrip() {
    if (m_strip.clip.frames.empty()) return;
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Export Strip To"), m_lastExportDir);
    if (dir.isEmpty()) return;
    m_lastExportDir = dir;
    const std::string name = stripName().toStdString();
    const std::filesystem::path folder = toPath(dir);
    auto files = fr::writeStrip(m_strip, folder, name, m_stripSources, false);
    if (!files && files.error().code == ErrorCode::IoError && files.error().message.find("already exists") != std::string::npos) {
        // Never replace a file without asking.
        if (QMessageBox::question(this, tr("Export Strip"), tr("%1 is already in that folder. Replace it and its GIF and JSON?").arg(qs(name + ".png"))) !=
            QMessageBox::Yes)
            return;
        files = fr::writeStrip(m_strip, folder, name, m_stripSources, true);
    }
    if (!files) {
        QMessageBox::warning(this, tr("Export Strip"), qs(files.error().message));
        return;
    }
    m_info->setText(tr("Saved %1, .gif and .json in %2.").arg(qs(name + ".png"), QDir::toNativeSeparators(dir)));
}

void FramesDialog::updateAddTo() {
    const bool has = !m_strip.clip.frames.empty();
    const bool fits = has && m_strip.cellWidth == m_target.width && m_strip.cellHeight == m_target.height;
    QString tip;
    if (m_target.width <= 0)
        tip = tr("No document is open. Open the first strip as a document; the next ones can then be added to it.");
    else if (has && !fits)
        tip = tr("“%1” is %2 × %3 px and this strip's cell is %4 × %5 px. Choose the document's size under Cell.")
                  .arg(m_target.name, QString::number(m_target.width), QString::number(m_target.height), QString::number(m_strip.cellWidth),
                       QString::number(m_strip.cellHeight));
    else
        tip = tr("Puts the strip's frames after the last frame of “%1”, under a tag with the strip's name. One undo step.").arg(m_target.name);
    m_addToButton->setToolTip(tip);
    m_addToButton->setEnabled(fits && m_target.width > 0 && m_addTo);
}

void FramesDialog::openDocument() {
    if (m_strip.clip.frames.empty() || !m_open) return;
    // The same document the command line makes (frames --project), so that
    // further strips can be added to it.
    auto doc = fr::stripOnDocument(m_strip, stripName().toStdString());
    if (!doc) {
        QMessageBox::warning(this, tr("Frames from Pictures"), qs(doc.error().message));
        return;
    }
    m_open(std::move(doc).value(), stripName());
    accept();
}

void FramesDialog::addToDocument() {
    if (m_strip.clip.frames.empty() || !m_addTo) return;
    QString why = m_addTo(m_strip, stripName());
    if (!why.isEmpty()) {
        // The core names its function first: the reader needs only the reason.
        const QLatin1String prefix("stripOnDocument: ");
        if (why.startsWith(prefix)) why.remove(0, prefix.size());
        QMessageBox::warning(this, tr("Frames from Pictures"), tr("The strip was not added: %1.").arg(why));
        return;
    }
    accept();
}

} // namespace acestudio::ui
