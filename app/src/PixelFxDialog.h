#pragma once

// Animation > Effect Generator: pixel effects made by code (core/PixelFx.h).
// Pick an effect, change its size, length, colours and seed, watch it play
// (or pause and step through it, on a dark or light backdrop), and open it as
// an animation document.

#include "acestudio/core/Document.h"
#include "acestudio/core/PixelFx.h"

#include <QDialog>

#include <functional>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSlider;
class QSpinBox;
class QTimer;
class QTreeWidget;

namespace acestudio::ui {

class PixelFxDialog : public QDialog {
    Q_OBJECT
public:
    using OpenFn = std::function<void(const std::vector<Image>&, const std::vector<int>&, const std::vector<AnimationTag>&, const QString&)>;
    explicit PixelFxDialog(OpenFn open, QWidget* parent = nullptr);

private:
    QString currentId() const;
    void effectChanged();   // a new effect: its own size, length and speed
    void rebuild();         // render with the current options
    void drawFrame();       // the current frame on the chosen backdrop; keeps playing if playing
    void nextFrame();
    void setPlaying(bool on);
    void openDocument();
    void exportFiles();
    void filter(const QString& text);

    OpenFn m_open;
    ::acestudio::pixelfx::Clip m_clip;
    ::acestudio::pixelfx::Options m_used;   // what m_clip was rendered with
    QString m_lastExportDir;
    int m_frame = 0;
    bool m_loading = false;
    bool m_playing = true;

    QTreeWidget* m_tree = nullptr;
    QLabel* m_preview = nullptr;
    QLabel* m_info = nullptr;
    QPushButton* m_playButton = nullptr;
    QSlider* m_scrub = nullptr;
    QLabel* m_frameLabel = nullptr;
    QComboBox* m_backdrop = nullptr;
    QSpinBox* m_size = nullptr;
    QSpinBox* m_frames = nullptr;
    QSpinBox* m_fps = nullptr;
    QSpinBox* m_seed = nullptr;
    QComboBox* m_palette = nullptr;
    QComboBox* m_glow = nullptr;
    QCheckBox* m_mirror = nullptr;
    QCheckBox* m_outline = nullptr;
    QCheckBox* m_reverse = nullptr;
    QComboBox* m_angle = nullptr;
    QComboBox* m_layer = nullptr;
    QPushButton* m_openButton = nullptr;
    QPushButton* m_exportButton = nullptr;
    QLineEdit* m_search = nullptr;
    QTimer* m_timer = nullptr;
    QTimer* m_debounce = nullptr;
};

} // namespace acestudio::ui
