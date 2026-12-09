#pragma once

#include <JuceHeader.h>
#include <vector>

/** Local library cache and private favorites. All public methods are non-audio-thread APIs. */
class PresetCatalog final : public juce::ChangeBroadcaster, private juce::Thread {
public:
  struct Entry {
    juce::File file;
    juce::String author;
    juce::String license;
    juce::StringArray tags;
    juce::String comment;
    juce::int64 size = 0;
    juce::int64 modified = 0;
  };

  /** Shared per-process catalog; constructors never recursively enumerate the library. */
  static PresetCatalog& instance();
  /** Explicit paths also allow tests to avoid the real user library/configuration. */
  PresetCatalog(juce::File root, juce::File storage, bool migrateLegacyFavorites = false);
  ~PresetCatalog() override;

  std::vector<Entry> snapshot() const;
  juce::Array<juce::File> directories() const;
  void updateDirectory(const juce::File& directory);
  juce::StringArray favorites() const;
  bool isFavorite(const juce::File& file) const;
  /** Nonblocking interprocess acquisition; false leaves persisted favorites unchanged. */
  bool setFavorite(const juce::File& file, bool enabled);
  void refresh();
  void setRoot(const juce::File& root);
  void update(const juce::File& file);
  void update(const juce::Array<juce::File>& files);
  bool remove(const juce::File& file);
  bool moved(const juce::File& previous, const juce::File& next);
  bool hasError() const;
  bool isRefreshing() const;

  static bool matches(const Entry& entry, const juce::String& search,
                      const juce::StringArray& tags);
  static bool readEntry(const juce::File& file, Entry& entry);
  static bool writeJson(const juce::File& target, const juce::var& state);
  static juce::String key(const juce::File& file);

private:
  void run() override;
  bool loadSnapshot();
  bool readFavorites(juce::StringArray& paths) const;
  bool writeFavorites(const juce::StringArray& paths);
  bool changeFavoritePaths(const juce::File& previous, const juce::File& next);
  bool persist();
  void sortEntries();
  void addDirectories(const juce::File& directory);

  mutable juce::CriticalSection mutex_;
  juce::File root_;
  const juce::File storage_;
  std::vector<Entry> entries_;
  juce::Array<juce::File> directories_;
  mutable juce::StringArray favorites_;
  bool requested_ = false;
  bool scanning_ = false;
  bool error_ = false;
  bool incomplete_ = false;
  mutable bool favorites_error_ = false;
  juce::uint64 revision_ = 0;
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetCatalog)
};