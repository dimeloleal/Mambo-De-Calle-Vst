#include "Editor.h"
juce::AudioProcessorEditor* MamboProcessor::createEditor() { return new MamboEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MamboProcessor(); }
