#pragma once

// Animation > Frames from Pictures: pictures as an image model draws them
// (one figure each, on a flat background) become an aligned strip
// (core/FrameStrip.h). Add the pictures in play order, watch the strip play,
// and open it as an animation document or export it.

#include "acestudio/core/Document.h"
#include "acestudio/core/FrameStrip.h"

#include <QDialog>
#include <QString>

#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;
class QTimer;

namespace acestudio::ui {

class FramesDialog : public QDialog {
    Q_OBJECT
public:
    using OpenFn = std::function<void(const std::vector<Image>&, const std::vector<int>&, const std::vector<AnimationTag>&, const QString&)>;
    explicit FramesDialog(OpenFn open, QWidget* parent = nullptr);
    ~FramesDialog() override;

private:
    struct Cache;     // pictures already read, shared with the worker
    struct Outcome;   // what a worker made
    void addPictures();
    void removeSelected();
    void moveSelected(int by);
    void schedule();        // an option or the list changed: build again soon
    void start();           // build the strip on a worker thread
    void finished();
    void showStrip();
    void drawFrame();       // the current frame on the chosen backdrop; keeps playing if playing
    void nextFrame();
    void setPlaying(bool on);
    void openDocument();
    void exportStrip();
    QString stripName() const;
    std::vector<std::string> sourceNames() const;

    OpenFn m_open;
    ::acestudio::frames::StripResult m_strip;
    std::vector<std::string> m_stripSources;   // the pictures m_strip was made from
    std::shared_ptr<Cache> m_cache;
    std::shared_ptr<Outcome> m_outcome;
    std::thread m_thread;
    bool m_running = false;
    bool m_again = false;   // something changed while a worker ran
    bool m_playing = true;
    int m_frame = 0;
    QString m_lastPictureDir;
    QString m_lastExportDir;

    QListWidget* m_list = nullptr;
    QPushButton* m_add = nullptr;
    QPushButton* m_remove = nullptr;
    QPushButton* m_up = nullptr;
    QPushButton* m_down = nullptr;
    QLabel* m_preview = nullptr;
    QPushButton* m_playButton = nullptr;
    QSlider* m_scrub = nullptr;
    QLabel* m_frameLabel = nullptr;
    QComboBox* m_backdrop = nullptr;
    QLabel* m_info = nullptr;
    QSpinBox* m_height = nullptr;
    QComboBox* m_anchor = nullptr;
    QComboBox* m_motion = nullptr;
    QSpinBox* m_ms = nullptr;
    QSpinBox* m_tolerance = nullptr;
    QSpinBox* m_colors = nullptr;
    QCheckBox* m_key = nullptr;
    QCheckBox* m_shadow = nullptr;
    QCheckBox* m_mirror = nullptr;
    QLineEdit* m_name = nullptr;
    QPushButton* m_openButton = nullptr;
    QPushButton* m_exportButton = nullptr;
    QTimer* m_timer = nullptr;
    QTimer* m_debounce = nullptr;
};

} // namespace acestudio::ui
