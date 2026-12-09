#pragma once
#ifndef PATCH_BANK_ARCHIVE_H
#define PATCH_BANK_ARCHIVE_H

#include <JuceHeader.h>

namespace PatchBankArchive {
  bool convertLegacyPatch(const juce::var& source, juce::var& converted);
  bool convertLegacyPatchFile(const juce::File& source, const juce::File& destination,
                              juce::String& error);
  bool exportFiles(const juce::Array<juce::File>& selected_items,
                   const juce::File& bank_root, const juce::File& output_file,
                   juce::String& error);
  juce::StringArray getImportConflicts(const juce::File& archive,
                                       const juce::File& destination_root);
  bool importArchive(const juce::File& archive, const juce::File& destination_root,
                     bool overwrite_existing, juce::String& error,
                     juce::Array<juce::File>* installed_files = nullptr);
  /** installed_files receives successfully committed files, including on partial failure. */
  bool importPatch(const juce::File& source, const juce::File& destination_folder,
                   bool overwrite_existing, juce::String& error,
                   juce::Array<juce::File>* installed_files = nullptr);
}

#endif // PATCH_BANK_ARCHIVE_H
