// AUSBLUTEN — sheets: the drawings the ink starts from
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace ab
{
// Any picture -> ink density 0..1 per grid cell (auto-levels paper vs. ink, cover-fit, row-major).
std::vector<float> inkMap (const juce::Image& img, int w, int h);

// Downscaled copy, used for storing an own picture inside a project.
juce::Image makeDisplayImage (const juce::Image& img, int maxW = 900, int maxH = 1200);

// The sheet library: Christoph's scans compiled in from assets/sheets ("asset:file.jpg")
// plus drawings generated in code ("gen:Name").
struct SheetInfo { juce::String id, name; bool scan; };
const std::vector<SheetInfo>& sheetLibrary();
juce::Image renderSheet (const juce::String& id);   // invalid image if unknown
juce::String sheetDisplayName (const juce::String& id);
juce::String defaultSheetId();

// handmade paper
juce::Image makePaper (int w, int h, int seed, bool forBackground);
}
