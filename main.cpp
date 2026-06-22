// Template for a pedal effect on the Hothouse DIY DSP Platform
// Copyright (c) 2026 Alex Gawley
//
//
// MIT License - see LICENSE file for details.

#include <cmath>

#include "daisy.h"
#include "hothouse.h"

using clevelandmusicco::Hothouse;
using daisy::AudioHandle;
using daisy::Led;

// ---------------------------------------------------------------------------
// Hardware
// ---------------------------------------------------------------------------
Hothouse hw;

// ---------------------------------------------------------------------------
// Bypass / LEDs
// ---------------------------------------------------------------------------
Led led_bypass;
bool bypass = true;

float SAMPLE_RATE = 48000.f;

float drive = 1.f;
float level = 0.5f;
float tone_state = 0.f;
float fc = 400.f * 20.f;
float tone_a = 1;

float Shape(float x, Hothouse::ToggleswitchPosition mode) {
  switch (mode) {
    case Hothouse::TOGGLESWITCH_UP:
      return tanh(x);  // symmetric (odd)
    case Hothouse::TOGGLESWITCH_MIDDLE:
      return fmaxf(-1.f, fminf(1.f, x));  // hard clip
    default:
      return tanhf(x + 0.3f) - tanhf(0.3f);  // asymmetric (even)
  }
}

// ---------------------------------------------------------------------------
// Audio callback
// ---------------------------------------------------------------------------
void AudioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {
  hw.ProcessAllControls();

  drive = powf(50.f, hw.GetKnobValue(Hothouse::KNOB_1));
  level = powf(hw.GetKnobValue(Hothouse::KNOB_2), 2.f) * 2.f;
  fc = 400.f * powf(20.f, hw.GetKnobValue(Hothouse::KNOB_3));  // filter cutoff
  tone_a = 1.f - expf(-2.f * 3.14159f * fc / SAMPLE_RATE);
  Hothouse::ToggleswitchPosition clip_mode = hw.GetToggleswitchPosition(Hothouse::TOGGLESWITCH_1);

  // --- Master bypass (footswitch 2) ---
  if (hw.switches[Hothouse::FOOTSWITCH_2].RisingEdge()) {
    bypass = !bypass;
  }

  // --- Process audio ---
  if (!bypass) {
    for (size_t i = 0; i < size; i++) {
      // Do something awesome with in[0][i] and in[1][i], write to out[0][i] and out[1][i]
      float dry = in[0][i];
      float shaped = Shape(dry * drive, clip_mode);               // 1-2: drive → shape
      tone_state += tone_a * (shaped - tone_state);               // 3:   tone (uses state!)
      out[0][i] = out[1][i] = bypass ? dry : tone_state * level;  // 4:   level
    }
  } else {
    // Fully bypassed — dry pass through
    for (size_t i = 0; i < size; i++) {
      out[0][i] = in[0][i];
      out[1][i] = in[1][i];
    }
  }
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------
int main() {
  hw.Init();
  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);

  // LEDs
  led_bypass.Init(hw.seed.GetPin(Hothouse::LED_2), false);

  hw.StartAdc();
  hw.StartAudio(AudioCallback);

  while (true) {
    hw.DelayMs(10);

    // LED 2: master bypass
    led_bypass.Set(bypass ? 0.0f : 1.0f);
    led_bypass.Update();

    hw.CheckResetToBootloader();
  }
  return 0;
}
