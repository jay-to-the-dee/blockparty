// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
//
// System audio capture with Core Audio process taps (macOS 14.2+):
//   1. a CATapDescription for a stereo mixdown of every process's output;
//   2. AudioHardwareCreateProcessTap() turns it into a tap object;
//   3. a private aggregate device holds the tap (clocked by the default
//      output device), and an IOProc on it receives the tapped audio.
// macOS asks the user for "system audio recording" permission the first
// time the device starts (NSAudioCaptureUsageDescription in Info.plist).
// If that is refused, the tap simply delivers silence.
#include "macsystemaudio.h"

#import <CoreAudio/AudioHardware.h>
#import <CoreAudio/AudioHardwareTapping.h>
#import <CoreAudio/CATapDescription.h>
#import <CoreAudio/CoreAudio.h>
#import <Foundation/Foundation.h>

#include <QCoreApplication>
#include <QtDebug>
#include <algorithm>
#include <atomic>
#include <vector>

#include "micengine.h"

struct MacSystemAudio::Impl {
  std::atomic<bool> pending{false};  // set-up still waiting in coreaudiod
  AudioObjectID tap = kAudioObjectUnknown;
  AudioObjectID aggregate = kAudioObjectUnknown;
  AudioDeviceIOProcID proc = nullptr;
  dispatch_queue_t queue = nil;
  dispatch_queue_t control = nil;  // runs AudioDeviceStart off the GUI thread
  std::vector<float> scratch;  // only touched on `queue`
};

namespace {

QString osStatusText(OSStatus s) {
  // Many Core Audio errors are four-character codes.
  const UInt32 be = CFSwapInt32HostToBig(static_cast<UInt32>(s));
  char c[5] = {0};
  memcpy(c, &be, 4);
  bool printable = true;
  for (int i = 0; i < 4; ++i) printable &= (c[i] >= 32 && c[i] < 127);
  return printable ? QStringLiteral("'%1' (%2)").arg(QString::fromLatin1(c, 4)).arg(s)
                   : QString::number(s);
}

NSString* defaultOutputUID() {
  AudioObjectPropertyAddress a = {kAudioHardwarePropertyDefaultSystemOutputDevice,
                                  kAudioObjectPropertyScopeGlobal,
                                  kAudioObjectPropertyElementMain};
  AudioObjectID dev = kAudioObjectUnknown;
  UInt32 size = sizeof(dev);
  if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, nullptr, &size, &dev) != noErr ||
      dev == kAudioObjectUnknown)
    return nil;
  a.mSelector = kAudioDevicePropertyDeviceUID;
  CFStringRef uid = nullptr;
  size = sizeof(uid);
  if (AudioObjectGetPropertyData(dev, &a, 0, nullptr, &size, &uid) != noErr || !uid) return nil;
  return (__bridge_transfer NSString*)uid;
}

// Hand the tapped audio to the engine as interleaved stereo float. The tap is
// a stereo mixdown; it is the last stream(s) of the aggregate's input, after
// any input streams the output sub-device might have.
void deliver(MicEngine* engine, const AudioBufferList* in, bool interleaved,
             std::vector<float>& scratch) {
  if (!in || in->mNumberBuffers == 0) return;
  const UInt32 n = in->mNumberBuffers;

  if (interleaved) {
    const AudioBuffer& b = in->mBuffers[n - 1];
    const UInt32 ch = b.mNumberChannels;
    if (ch == 0 || !b.mData) return;
    const float* s = static_cast<const float*>(b.mData);
    const UInt32 frames = b.mDataByteSize / (sizeof(float) * ch);
    if (ch == 2) {
      engine->pushStereo(s, frames);
      return;
    }
    scratch.resize(size_t(frames) * 2);
    for (UInt32 f = 0; f < frames; ++f) {
      scratch[2 * f] = s[f * ch];
      scratch[2 * f + 1] = ch > 1 ? s[f * ch + 1] : s[f * ch];
    }
    engine->pushStereo(scratch.data(), frames);
  } else {
    const AudioBuffer& L = in->mBuffers[n >= 2 ? n - 2 : n - 1];
    const AudioBuffer& R = in->mBuffers[n - 1];
    if (!L.mData || !R.mData) return;
    const UInt32 frames = std::min(L.mDataByteSize, R.mDataByteSize) / sizeof(float);
    const float* l = static_cast<const float*>(L.mData);
    const float* r = static_cast<const float*>(R.mData);
    scratch.resize(size_t(frames) * 2);
    for (UInt32 f = 0; f < frames; ++f) {
      scratch[2 * f] = l[f];
      scratch[2 * f + 1] = r[f];
    }
    engine->pushStereo(scratch.data(), frames);
  }
}

}  // namespace

MacSystemAudio::MacSystemAudio() : d(new Impl) {}

MacSystemAudio::~MacSystemAudio() { stop(false); }

bool MacSystemAudio::isSupported() {
  if (@available(macOS 14.2, *)) return true;
  return false;
}

bool MacSystemAudio::running() const { return d->aggregate != kAudioObjectUnknown; }

bool MacSystemAudio::start(MicEngine* engine, QString* error,
                           std::function<void(const QString&)> on_async_error) {
  stop();
  if (@available(macOS 14.2, *)) {
    auto fail = [&](const QString& what, OSStatus s) {
      *error = QCoreApplication::translate("MacSystemAudio", "System audio: %1 failed (%2)")
                   .arg(what, osStatusText(s));
      qWarning().noquote() << *error;
      stop();
      return false;
    };

    NSString* output_uid = defaultOutputUID();
    if (!output_uid) {
      *error = QCoreApplication::translate("MacSystemAudio", "System audio: no output device");
      return false;
    }

    CATapDescription* desc =
        [[CATapDescription alloc] initStereoGlobalTapButExcludeProcesses:@[]];
    desc.name = @"Blockparty";
    desc.privateTap = YES;
    desc.muteBehavior = CATapUnmuted;

    OSStatus err = AudioHardwareCreateProcessTap(desc, &d->tap);
    if (err != noErr) return fail(QStringLiteral("creating the tap"), err);

    AudioStreamBasicDescription asbd = {};
    UInt32 size = sizeof(asbd);
    AudioObjectPropertyAddress fmt = {kAudioTapPropertyFormat, kAudioObjectPropertyScopeGlobal,
                                      kAudioObjectPropertyElementMain};
    err = AudioObjectGetPropertyData(d->tap, &fmt, 0, nullptr, &size, &asbd);
    if (err != noErr) return fail(QStringLiteral("reading the tap format"), err);
    if (asbd.mFormatID != kAudioFormatLinearPCM || !(asbd.mFormatFlags & kAudioFormatFlagIsFloat) ||
        asbd.mBitsPerChannel != 32)
      return fail(QStringLiteral("the tap format check"), kAudioHardwareUnsupportedOperationError);
    const bool interleaved = !(asbd.mFormatFlags & kAudioFormatFlagIsNonInterleaved);

    NSDictionary* agg = @{
      @kAudioAggregateDeviceNameKey : @"Blockparty System Audio",  // hidden by name in mainwindow.cpp
      @kAudioAggregateDeviceUIDKey : [NSUUID UUID].UUIDString,
      @kAudioAggregateDeviceMainSubDeviceKey : output_uid,
      @kAudioAggregateDeviceIsPrivateKey : @YES,
      @kAudioAggregateDeviceIsStackedKey : @NO,
      @kAudioAggregateDeviceTapAutoStartKey : @YES,
      @kAudioAggregateDeviceSubDeviceListKey : @[ @{@kAudioSubDeviceUIDKey : output_uid} ],
      @kAudioAggregateDeviceTapListKey : @[ @{
        @kAudioSubTapDriftCompensationKey : @YES,
        @kAudioSubTapUIDKey : desc.UUID.UUIDString,
      } ],
    };
    err = AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)agg, &d->aggregate);
    if (err != noErr) return fail(QStringLiteral("creating the aggregate device"), err);

    engine->beginExternal(QCoreApplication::translate("MacSystemAudio", "System audio"),
                          int(asbd.mSampleRate));

    d->queue = dispatch_queue_create("io.github.jay-to-the-dee.blockparty.systemaudio",
                                     DISPATCH_QUEUE_SERIAL);
    d->control = dispatch_queue_create("io.github.jay-to-the-dee.blockparty.control",
                                       DISPATCH_QUEUE_SERIAL);

    // Registering the IO callback and starting the device both wait in
    // coreaudiod until the user answers the "system audio recording"
    // prompt the first time (forever, where nobody can answer it), so do
    // them off the GUI thread. stop() synchronises with this queue.
    Impl* impl = d.get();
    const AudioObjectID aggregate = d->aggregate;
    dispatch_queue_t io_queue = d->queue;
    const double rate = asbd.mSampleRate;
    const UInt32 channels = asbd.mChannelsPerFrame;
    impl->pending = true;
    dispatch_async(d->control, ^{
      AudioDeviceIOProcID proc = nullptr;
      const char* step = "creating the IO callback";
      OSStatus s = AudioDeviceCreateIOProcIDWithBlock(
          &proc, aggregate, io_queue,
          ^(const AudioTimeStamp*, const AudioBufferList* in, const AudioTimeStamp*,
            AudioBufferList*, const AudioTimeStamp*) {
            deliver(engine, in, interleaved, impl->scratch);
          });
      if (s == noErr) {
        impl->proc = proc;
        step = "starting capture";
        s = AudioDeviceStart(aggregate, proc);
      }
      impl->pending = false;
      if (s == noErr) {
        qInfo().noquote() << "System audio tap running:" << rate << "Hz," << channels << "ch,"
                          << (interleaved ? "interleaved" : "planar");
        return;
      }
      const QString msg =
          QCoreApplication::translate("MacSystemAudio", "System audio: %1 failed (%2)")
              .arg(QString::fromLatin1(step), osStatusText(s));
      qWarning().noquote() << msg;
      if (on_async_error)
        QMetaObject::invokeMethod(qApp, [on_async_error, msg] { on_async_error(msg); },
                                  Qt::QueuedConnection);
    });
    return true;
  }
  *error = QCoreApplication::translate("MacSystemAudio", "System audio needs macOS 14.2 or later");
  return false;
}

void MacSystemAudio::stop(bool wait_for_pending) {
  if (d->pending && !wait_for_pending) {
    // Quitting while macOS's permission prompt is still open: don't wait
    // for it. coreaudiod drops the tap and aggregate when the process ends.
    // The pending block still points at Impl, so leave that allocated.
    (void)d.release();
    d.reset(new Impl);
    return;
  }
  if (d->control) {
    dispatch_sync(d->control, ^{});  // wait for a pending set-up to finish
    d->control = nil;
  }
  if (d->proc) {
    AudioDeviceStop(d->aggregate, d->proc);
    AudioDeviceDestroyIOProcID(d->aggregate, d->proc);
    d->proc = nullptr;
  }
  if (d->queue) {
    dispatch_sync(d->queue, ^{});  // let any callback in flight finish
    d->queue = nil;
  }
  if (d->aggregate != kAudioObjectUnknown) {
    AudioHardwareDestroyAggregateDevice(d->aggregate);
    d->aggregate = kAudioObjectUnknown;
  }
  if (d->tap != kAudioObjectUnknown) {
    if (@available(macOS 14.2, *)) AudioHardwareDestroyProcessTap(d->tap);
    d->tap = kAudioObjectUnknown;
  }
}
