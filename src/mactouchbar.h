// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
#pragma once

#include <QObject>
#include <QString>
#include <memory>

class QTimer;
class QWidget;
class TouchBarAnalyzer;

// Mirrors the analyzer on a MacBook Pro Touch Bar, in two ways:
//  - while Blockparty is the active app, its Touch Bar is the analyzer
//    (public NSTouchBar API, as touchbar_nyancat does);
//  - while another app is in front, a button in the Control Strip brings the
//    analyzer up over that app's Touch Bar, with a close box to put it back.
//    This uses the same private DFRFoundation/NSTouchBar calls as Pock and
//    MTMR; if this macOS lacks them, the button just doesn't appear.
class MacTouchBar : public QObject {
  Q_OBJECT

 public:
  MacTouchBar(TouchBarAnalyzer* analyzer, QWidget* window, QObject* parent = nullptr);
  ~MacTouchBar() override;

  // True if this Mac can show a Touch Bar at all (also macOS 10.12.2+).
  static bool isAvailable();
  // What the detection found, for --touch-bar-info.
  static QString detectionReport();
  void setEnabled(bool on);
  bool enabled() const { return enabled_; }
  // Whether the over-other-apps Control Strip button could be added.
  bool controlStripButton() const;
  // Pick up changed settings now rather than within the next second.
  void refresh() { if (enabled_) housekeeping(); }

 private:
  void tick();
  void housekeeping();

  struct Impl;
  std::unique_ptr<Impl> d;
  TouchBarAnalyzer* analyzer_;
  QWidget* window_;
  QTimer* frame_timer_;
  QTimer* house_timer_;
  bool enabled_ = false;
};
