// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
#include "winsystemaudio.h"

#include <QCoreApplication>
#include <QMetaObject>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <chrono>
#include <thread>
#include <vector>

#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#include <ks.h>
#include <ksmedia.h>

#include "micengine.h"

namespace {

template <class T>
void release(T*& p) {
  if (p) p->Release();
  p = nullptr;
}

QString defaultOutputId(IMMDeviceEnumerator* en) {
  IMMDevice* dev = nullptr;
  if (FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev))) return {};
  LPWSTR id = nullptr;
  QString result;
  if (SUCCEEDED(dev->GetId(&id))) {
    result = QString::fromWCharArray(id);
    CoTaskMemFree(id);
  }
  dev->Release();
  return result;
}

// One open loopback stream on the default output.
struct Stream {
  IAudioClient* client = nullptr;
  IAudioCaptureClient* capture = nullptr;
  WAVEFORMATEX* format = nullptr;
  bool is_float = false;
  QString device_id;

  ~Stream() { close(); }
  void close() {
    if (client) client->Stop();
    release(capture);
    release(client);
    if (format) CoTaskMemFree(format);
    format = nullptr;
  }

  // Returns an empty string on success, else what went wrong.
  QString open(IMMDeviceEnumerator* en) {
    close();
    IMMDevice* dev = nullptr;
    if (FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev)))
      return QCoreApplication::translate("WinSystemAudio", "No audio output device");
    LPWSTR id = nullptr;
    if (SUCCEEDED(dev->GetId(&id))) {
      device_id = QString::fromWCharArray(id);
      CoTaskMemFree(id);
    }
    HRESULT hr = dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                               reinterpret_cast<void**>(&client));
    dev->Release();
    if (FAILED(hr)) return QStringLiteral("IAudioClient: 0x%1").arg(ulong(hr), 8, 16, QChar('0'));
    if (FAILED(client->GetMixFormat(&format)))
      return QStringLiteral("GetMixFormat failed");

    // The shared-mode mix format is almost always 32-bit float; 16-bit PCM
    // is handled too.
    is_float = format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ||
               (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
                reinterpret_cast<WAVEFORMATEXTENSIBLE*>(format)->SubFormat ==
                    KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
    if (!is_float && format->wBitsPerSample != 16)
      return QStringLiteral("Unsupported output format (%1-bit)").arg(format->wBitsPerSample);

    const REFERENCE_TIME buffer = 200000;  // 20 ms, in 100 ns units
    hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, buffer, 0,
                            format, nullptr);
    if (FAILED(hr)) return QStringLiteral("Initialize: 0x%1").arg(ulong(hr), 8, 16, QChar('0'));
    if (FAILED(client->GetService(__uuidof(IAudioCaptureClient),
                                  reinterpret_cast<void**>(&capture))))
      return QStringLiteral("GetService failed");
    if (FAILED(client->Start())) return QStringLiteral("Start failed");
    return {};
  }
};

}  // namespace

struct WinSystemAudio::Impl {
  std::thread thread;
  std::atomic<bool> stop{false};
  std::atomic<bool> running{false};
};

WinSystemAudio::WinSystemAudio() : d(new Impl) {}

WinSystemAudio::~WinSystemAudio() { stop(); }

bool WinSystemAudio::running() const { return d->running; }

bool WinSystemAudio::start(MicEngine* engine, QString* error) {
  stop();

  // Check on this thread that capture can start, so the error shows at once;
  // the capture thread then opens its own stream.
  {
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IMMDeviceEnumerator* en = nullptr;
    QString err;
    int rate = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&en)))) {
      err = QStringLiteral("No audio device enumerator");
    } else {
      Stream s;
      err = s.open(en);
      if (err.isEmpty()) rate = int(s.format->nSamplesPerSec);
    }
    release(en);
    if (SUCCEEDED(co)) CoUninitialize();
    if (!err.isEmpty()) {
      if (error)
        *error = QCoreApplication::translate("WinSystemAudio", "System audio didn't start: %1")
                     .arg(err);
      return false;
    }
    engine->beginExternal(QCoreApplication::translate("WinSystemAudio", "System audio"), rate);
  }

  d->stop = false;
  d->running = true;
  d->thread = std::thread([this, engine] {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IMMDeviceEnumerator* en = nullptr;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                     __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&en));
    Stream s;
    std::vector<float> lr;
    using Clock = std::chrono::steady_clock;
    auto last_data = Clock::now();
    auto last_check = Clock::now();
    int rate = 0;
    bool open = false;

    while (!d->stop && en) {
      const auto now = Clock::now();
      if (!open) {
        open = s.open(en).isEmpty();
        if (!open) {
          std::this_thread::sleep_for(std::chrono::milliseconds(500));
          continue;
        }
        const int new_rate = int(s.format->nSamplesPerSec);
        if (rate && new_rate != rate) {
          // A new default device at another rate: restart the engine's
          // stream at that rate (on the GUI thread, as it wants).
          QMetaObject::invokeMethod(engine, [engine, new_rate] {
            engine->beginExternal(
                QCoreApplication::translate("WinSystemAudio", "System audio"), new_rate);
          });
        }
        rate = new_rate;
        last_data = now;
      }

      // Follow the default output (headphones plugged in, say).
      if (now - last_check > std::chrono::seconds(1)) {
        last_check = now;
        if (defaultOutputId(en) != s.device_id) {
          s.close();
          open = false;
          continue;
        }
      }

      UINT32 packet = 0;
      HRESULT hr = s.capture->GetNextPacketSize(&packet);
      if (FAILED(hr)) {  // e.g. AUDCLNT_E_DEVICE_INVALIDATED
        s.close();
        open = false;
        continue;
      }
      if (packet == 0) {
        // Loopback delivers nothing while nothing plays. Feed silence for
        // the time that passed, so the bars fall rather than freeze.
        const auto idle = now - last_data;
        if (idle > std::chrono::milliseconds(30)) {
          const qint64 frames =
              std::chrono::duration_cast<std::chrono::microseconds>(idle).count() * rate /
              1000000;
          lr.assign(size_t(frames) * 2, 0.0f);
          engine->pushStereo(lr.data(), frames);
          last_data = now;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        continue;
      }

      while (packet > 0) {
        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        if (FAILED(s.capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr))) break;
        const int ch = s.format->nChannels;
        lr.resize(size_t(frames) * 2);
        if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) || !data || ch <= 0) {
          std::fill(lr.begin(), lr.end(), 0.0f);
        } else if (s.is_float) {
          const float* in = reinterpret_cast<const float*>(data);
          for (UINT32 f = 0; f < frames; ++f) {
            lr[2 * f] = in[f * ch];
            lr[2 * f + 1] = ch > 1 ? in[f * ch + 1] : in[f * ch];
          }
        } else {
          const int16_t* in = reinterpret_cast<const int16_t*>(data);
          for (UINT32 f = 0; f < frames; ++f) {
            lr[2 * f] = in[f * ch] / 32768.0f;
            lr[2 * f + 1] = (ch > 1 ? in[f * ch + 1] : in[f * ch]) / 32768.0f;
          }
        }
        engine->pushStereo(lr.data(), frames);
        s.capture->ReleaseBuffer(frames);
        if (FAILED(s.capture->GetNextPacketSize(&packet))) break;
      }
      last_data = Clock::now();
    }
    s.close();
    release(en);
    CoUninitialize();
  });
  return true;
}

void WinSystemAudio::stop() {
  if (!d->thread.joinable()) return;
  d->stop = true;
  d->thread.join();
  d->running = false;
}
