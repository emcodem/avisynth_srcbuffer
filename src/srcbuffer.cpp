// SrcBuffer: frame buffer for AviSynth+ that lets any source filter read its file in order.
// Copyright (C) 2026 emcodem
// SPDX-License-Identifier: GPL-2.0-or-later
//
// This program is free software; you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation; either version 2 of the License, or (at your option) any later
// version. It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
//
//   Source(...).SrcBuffer(int frames=24, int max_mb=1024, bool seek=true)
// Place it directly after a source filter; Prefetch goes behind it, never between the two.
// The source is read strictly forward by one thread at a time (whichever thread asks first); every frame read on the way
// is kept, so requests in any order from any number of threads do not make the source seek. The number of kept frames
// starts at `frames` and grows with the distance requests really reach back, up to max_mb. A request far away from the
// read position is one real seek; with seek=false the source is read again from frame 0 / read through instead
// (for sources that return wrong frames after a seek).
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define SRCBUFFER_EXPORT extern "C" __declspec(dllexport)
#else
#define SRCBUFFER_EXPORT extern "C" __attribute__((visibility("default")))
#endif
#include <avisynth.h>
#include <algorithm>
#include <condition_variable>
#include <list>
#include <mutex>
#include <unordered_map>

const AVS_Linkage* AVS_linkage = nullptr;

namespace {

constexpr int kMinFrames = 8;     // kept even if max_mb is smaller than that
constexpr int kMaxFrames = 1000;

class SrcBuffer : public GenericVideoFilter {
  struct Entry { PVideoFrame f; std::list<int>::iterator age; };
  std::unordered_map<int, Entry> store; std::list<int> order;  // order: oldest read first
  std::mutex m; std::condition_variable cv;
  bool reading = false; int next = -1;      // next = frame the source delivers without a seek, -1 = unknown
  int cap, maxCap;                          // frames kept now / at most
  int reach = 4;                            // how far requests reach back behind the read position
  const bool seek;
  void put(int n, const PVideoFrame& f) {
    auto it = store.find(n);
    if (it != store.end()) { order.splice(order.end(), order, it->second.age); it->second.f = f; }
    else { order.push_back(n); store.emplace(n, Entry{f, std::prev(order.end())}); }
    while ((int)store.size() > cap) { store.erase(order.front()); order.pop_front(); }
  }
public:
  SrcBuffer(PClip c, int frames, int mb, bool s, IScriptEnvironment* env) : GenericVideoFilter(c), seek(s) {
    if (frames < 1 || mb < 1) env->ThrowError("SrcBuffer: frames and max_mb must be at least 1");
    long long bytes = std::max(1LL, (long long)vi.BMPSize());
    maxCap = (int)std::min<long long>(kMaxFrames, std::max<long long>(kMinFrames, mb * 1048576LL / bytes)); cap = std::min(frames, maxCap);
  }
  int __stdcall SetCacheHints(int h, int) override { return h == CACHE_GET_MTMODE ? MT_NICE_FILTER : 0; }
  PVideoFrame __stdcall GetFrame(int n, IScriptEnvironment* env) override {
    n = std::max(0, std::min(n, vi.num_frames - 1));
    std::unique_lock<std::mutex> l(m);
    for (;;) {
      auto it = store.find(n);
      if (it != store.end()) {
        int back = next - 1 - n;                      // learn how far requests reach back
        if (back > reach && back <= maxCap) { reach = back; cap = std::max(cap, std::min(maxCap, reach * 3 / 2 + 4)); }
        return it->second.f;
      }
      if (reading) { cv.wait(l); continue; }
      int start;
      if (next >= 0 && n >= next && (n - next < cap || !seek)) start = next;                        // read on
      else {
        if (next >= 0 && n < next && next - n <= maxCap) cap = std::min(maxCap, cap + (next - n)); // dropped too early
        start = seek ? std::max(0, n - reach) : 0;                                                  // seek, a little early
      }
      reading = true; next = -1;
      try {
        for (int i = start; i <= n; i++) {
          l.unlock(); PVideoFrame f;
          try { f = child->GetFrame(i, env); } catch (...) { l.lock(); throw; }
          l.lock(); put(i, f); next = i + 1; cv.notify_all();
          if (i == n) { reading = false; cv.notify_all(); return f; }
        }
      } catch (...) { reading = false; next = -1; cv.notify_all(); throw; }
    }
  }
};
AVSValue __cdecl Create(AVSValue args, void*, IScriptEnvironment* env) {
  PClip clip = args[0].AsClip();
  if (!clip->GetVideoInfo().HasVideo()) return args[0];    // audio only: nothing to buffer
  return new SrcBuffer(clip, args[1].AsInt(24), args[2].AsInt(1024), args[3].AsBool(true), env);
}

} // namespace

SRCBUFFER_EXPORT const char* __stdcall AvisynthPluginInit3(IScriptEnvironment* env, const AVS_Linkage* const vectors) {
  AVS_linkage = vectors;
  env->CheckVersion(8);
  env->AddFunction("SrcBuffer", "c[frames]i[max_mb]i[seek]b", Create, nullptr);
  return "SrcBuffer: in-order reading for source filters";
}
