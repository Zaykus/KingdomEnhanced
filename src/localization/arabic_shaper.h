#pragma once
#include <string>

// Checks if a UTF-8 string contains Arabic characters
bool HasArabic(const std::string& str);

// Contextually shapes and Bidi-reorders a static Arabic UTF-8 string for LTR renderers like Dear ImGui
// Skips unformatted printf format templates (containing %d, %s, %.1f, etc.)
std::string ShapeArabic(const std::string& input);

// Contextually shapes and Bidi-reorders an ALREADY-formatted / dynamic Arabic UTF-8 string
// Safe for strings containing literal '%', leading +/- numbers, newlines, and ImGui '##id' suffixes
std::string ShapeDynamic(const std::string& input);
