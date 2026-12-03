#pragma once

class CrossPointSettings;

namespace dictionarydefaults {

// Fill unassigned automatic slots from installed EN/ES resource folders.
// Sticky can also use the only installed definition dictionary. Existing names
// and explicit None are preserved. Returns whether names changed.
bool apply(CrossPointSettings& settings, bool useOnlyInstalledDefinition = false);

}  // namespace dictionarydefaults
