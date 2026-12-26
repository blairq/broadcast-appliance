// ============================================================================
// src/app/audio/SinVoz.cpp — Habla en un programa sin voz (sin BA_HAVE_VOZ)
//
// Voz, VozPrompter y la atención la guardan por unique_ptr aunque nunca la crean sin voz: el
// destructor tiene que existir igual. Va en lugar de Habla.cpp (src/app/CMakeLists.txt): una
// versión sin el módulo «asistente» no lleva sherpa-onnx.
// ============================================================================
#include "audio/Habla.hpp"

namespace ba::app::audio {

struct Habla::Motor {};

Habla::Habla() = default;
Habla::~Habla() = default;

} // namespace ba::app::audio
