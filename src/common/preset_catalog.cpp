#include "preset_catalog.h"
#include "load_save.h"

#include <algorithm>
#include <map>

namespace {
  constexpr juce::int64 maxCatalogBytes = 32 * 1024 * 1024;
  constexpr size_t maxEntries = 32768;

  bool readJson(const juce::File& file, juce::var& state, juce::int64 limit) {
    juce::FileInputStream stream(file);
    juce::MemoryBlock bytes;
    if (!stream.openedOk() || stream.getTotalLength() > limit)
      return false;
    stream.readIntoMemoryBlock(bytes, static_cast<int>(limit + 1));
    if (bytes.getSize() == 0
        || bytes.getSize() > static_cast<size_t>(limit))
      return false;
    const auto* data = static_cast<const char*>(bytes.getData());
    return juce::CharPointer_UTF8::isValidString(data, static_cast<int>(bytes.getSize()))
        && juce::JSON::parse(juce::String::fromUTF8(data, static_cast<int>(bytes.getSize())), state).wasOk()
        && state.isObject();
  }
}

PresetCatalog& PresetCatalog::instance() {
  static PresetCatalog catalog(LoadSave::getBankDirectory(),
      LoadSave::getConfigFile().getSiblingFile("preset-library"), true);
  return catalog;
}

PresetCatalog::PresetCatalog(juce::File root, juce::File storage, bool migrateLegacyFavorites)
    : juce::Thread("Preset catalog"), root_(root), storage_(storage) {
  const bool loaded = loadSnapshot();
  if (!loaded) {
    entries_.clear();
    directories_.clear();
  }
  if (!readFavorites(favorites_))
    favorites_error_ = true;
  if (migrateLegacyFavorites && !storage_.getChildFile("favorites.json").existsAsFile()) {
    juce::InterProcessLock processLock("HelmBoyPresetFavorites-"
        + juce::String::toHexString(storage_.getFullPathName().hashCode64()));
    if (processLock.enter(0)) {
      if (!storage_.getChildFile("favorites.json").existsAsFile()) {
        const auto config = LoadSave::getConfigVar();
        const auto* paths = config["preset_favorites"].getArray();
        if (paths != nullptr)
          for (const auto& path : *paths)
            if (path.isString() && juce::File::isAbsolutePath(path.toString())
                && favorites_.size() < static_cast<int>(maxEntries))
              favorites_.addIfNotAlreadyThere(key(juce::File(path.toString())));
        favorites_error_ = !writeFavorites(favorites_) || favorites_error_;
      }
      processLock.exit();
    }
    else
      favorites_error_ = true;
  }
  if (!loaded)
    refresh();
}

PresetCatalog::~PresetCatalog() {
  signalThreadShouldExit();
  notify();
  stopThread(-1);
}

juce::String PresetCatalog::key(const juce::File& file) {
  auto path = file.getFullPathName().replaceCharacter('\\', '/');
#if JUCE_WINDOWS
  path = path.toLowerCase();
#endif
  return path;
}

bool PresetCatalog::writeJson(const juce::File& target, const juce::var& state) {
  if (target.isDirectory())
    return false;
  if (target.getParentDirectory().createDirectory().failed())
    return false;
  const juce::String text = juce::JSON::toString(state);
  juce::TemporaryFile temporary(target);
  {
    juce::FileOutputStream stream(temporary.getFile());
    if (!stream.openedOk() || !stream.writeText(text, false, false, "\n"))
      return false;
    stream.flush();
    if (stream.getStatus().failed())
      return false;
  }
  return temporary.overwriteTargetFileWithTemporary();
}

bool PresetCatalog::readEntry(const juce::File& file, Entry& entry) {
  juce::var state;
  if (!LoadSave::isSupportedPatchFile(file) || !LoadSave::readPresetFile(file, state, 4 * 1024 * 1024))
    return false;
  entry.file = file;
  entry.author = LoadSave::getAuthor(state);
  entry.license = LoadSave::getLicense(state);
  entry.tags = LoadSave::getPresetTags(state);
  entry.comment = LoadSave::getPresetComment(state);
  entry.size = file.getSize();
  entry.modified = file.getLastModificationTime().toMilliseconds();
  return true;
}

std::vector<PresetCatalog::Entry> PresetCatalog::snapshot() const {
  const juce::ScopedLock lock(mutex_);
  return entries_;
}

juce::Array<juce::File> PresetCatalog::directories() const {
  const juce::ScopedLock lock(mutex_);
  return directories_;
}

void PresetCatalog::addDirectories(const juce::File& directory) {
  auto parent = directory;
  while (parent.isAChildOf(root_) && directories_.size() < static_cast<int>(maxEntries)) {
    directories_.addIfNotAlreadyThere(parent);
    parent = parent.getParentDirectory();
  }
}

void PresetCatalog::updateDirectory(const juce::File& directory) {
  {
    const juce::ScopedLock lock(mutex_);
    ++revision_;
    addDirectories(directory);
    FileSorterAscending sorter;
    directories_.sort(sorter);
    error_ = !persist();
  }
  sendChangeMessage();
}

juce::StringArray PresetCatalog::favorites() const {
  const juce::ScopedLock lock(mutex_);
  juce::StringArray latest;
  favorites_error_ = !readFavorites(latest);
  if (!favorites_error_)
    favorites_ = latest;
  return favorites_;
}

bool PresetCatalog::isFavorite(const juce::File& file) const {
  return file != juce::File() && favorites().contains(key(file));
}

bool PresetCatalog::readFavorites(juce::StringArray& paths) const {
  const auto file = storage_.getChildFile("favorites.json");
  if (!file.existsAsFile())
    return true;
  juce::var state;
  if (!readJson(file, state, maxCatalogBytes) || !state["version"].isInt()
      || static_cast<int>(state["version"]) != 1)
    return false;
  const auto* items = state["paths"].getArray();
  if (items == nullptr || static_cast<size_t>(items->size()) > maxEntries)
    return false;
  juce::StringArray normalized;
  for (const auto& item : *items) {
    if (!item.isString() || !juce::File::isAbsolutePath(item.toString()))
      return false;
    normalized.addIfNotAlreadyThere(key(juce::File(item.toString())));
  }
  paths = std::move(normalized);
  return true;
}

bool PresetCatalog::writeFavorites(const juce::StringArray& paths) {
  juce::Array<juce::var> items;
  for (const auto& path : paths)
    items.add(path);
  auto* state = new juce::DynamicObject();
  state->setProperty("version", 1);
  state->setProperty("paths", items);
  return writeJson(storage_.getChildFile("favorites.json"), juce::var(state));
}

bool PresetCatalog::setFavorite(const juce::File& file, bool enabled) {
  if (file == juce::File())
    return false;
  const juce::ScopedLock lock(mutex_);
  juce::InterProcessLock processLock("HelmBoyPresetFavorites-" + juce::String::toHexString(storage_.getFullPathName().hashCode64()));
  if (!processLock.enter(0))
  {
    favorites_error_ = true;
    return false;
  }
  juce::StringArray paths;
  bool ok = readFavorites(paths);
  if (enabled)
    paths.addIfNotAlreadyThere(key(file));
  else
    paths.removeString(key(file));
  ok = ok && static_cast<size_t>(paths.size()) <= maxEntries && writeFavorites(paths);
  processLock.exit();
  if (ok)
    favorites_ = paths;
  favorites_error_ = !ok;
  sendChangeMessage();
  return ok;
}

bool PresetCatalog::changeFavoritePaths(const juce::File& previous, const juce::File& next) {
  const juce::ScopedLock lock(mutex_);
  juce::InterProcessLock processLock("HelmBoyPresetFavorites-" + juce::String::toHexString(storage_.getFullPathName().hashCode64()));
  if (!processLock.enter(0))
  {
    favorites_error_ = true;
    return false;
  }
  juce::StringArray paths;
  bool ok = readFavorites(paths);
  bool changed = false;
  const auto original = paths;
  for (const auto& path : original) {
    const juce::File file(path);
    if (file == previous || file.isAChildOf(previous)) {
      paths.removeString(path);
      if (next != juce::File())
        paths.addIfNotAlreadyThere(key(file == previous ? next
            : next.getChildFile(file.getRelativePathFrom(previous))));
      changed = true;
    }
  }
  if (changed)
    ok = ok && writeFavorites(paths);
  processLock.exit();
  if (ok)
    favorites_ = paths;
  favorites_error_ = !ok;
  return ok;
}

void PresetCatalog::sortEntries() {
  std::sort(entries_.begin(), entries_.end(), [](const Entry& first, const Entry& second) {
    return FileSorterAscending::compareElements(first.file, second.file) < 0;
  });
  FileSorterAscending sorter;
  directories_.sort(sorter);
}

bool PresetCatalog::loadSnapshot() {
  juce::var state;
  if (!readJson(storage_.getChildFile("index.json"), state, maxCatalogBytes)
      || !state["version"].isInt() || static_cast<int>(state["version"]) != 1
      || !state["directories"].isArray() || state["root"].toString() != key(root_))
    return false;
  const auto* items = state["entries"].getArray();
  if (items == nullptr || static_cast<size_t>(items->size()) > maxEntries)
    return false;
  std::map<juce::String, Entry> unique;
  for (const auto& item : *items) {
    if (!item.isObject() || !item["path"].isString()
        || !juce::File::isAbsolutePath(item["path"].toString()))
      return false;
    Entry entry;
    entry.file = juce::File(item["path"].toString());
    if (!entry.file.isAChildOf(root_) || !LoadSave::isSupportedPatchFile(entry.file))
      return false;
    entry.author = item["author"].toString();
    entry.license = item["license"].toString();
    entry.tags = LoadSave::getPresetTags(item);
    entry.comment = LoadSave::getPresetComment(item);
    entry.size = static_cast<juce::int64>(item["size"]);
    entry.modified = static_cast<juce::int64>(item["modified"]);
    unique[key(entry.file)] = std::move(entry);
  }
  entries_.clear();
  for (auto& pair : unique)
    entries_.push_back(std::move(pair.second));
  directories_.clear();
  if (const auto* directories = state["directories"].getArray()) {
    if (static_cast<size_t>(directories->size()) > maxEntries)
      return false;
    for (const auto& path : *directories) {
      if (!path.isString() || !juce::File::isAbsolutePath(path.toString()))
        return false;
      const juce::File directory(path.toString());
      if (!directory.isAChildOf(root_))
        return false;
      directories_.addIfNotAlreadyThere(directory);
    }
  }
  sortEntries();
  incomplete_ = static_cast<bool>(state["incomplete"]);
  return true;
}

bool PresetCatalog::persist() {
  juce::Array<juce::var> items;
  for (const auto& entry : entries_) {
    auto* item = new juce::DynamicObject();
    item->setProperty("path", entry.file.getFullPathName());
    item->setProperty("author", entry.author);
    item->setProperty("license", entry.license);
    item->setProperty("metadata", LoadSave::createPresetMetadataVar(entry.tags, entry.comment));
    item->setProperty("size", entry.size);
    item->setProperty("modified", entry.modified);
    items.add(juce::var(item));
  }
  auto* state = new juce::DynamicObject();
  state->setProperty("version", 1);
  state->setProperty("root", key(root_));
  state->setProperty("entries", items);
  state->setProperty("incomplete", incomplete_);
  juce::Array<juce::var> directories;
  for (const auto& directory : directories_)
    directories.add(directory.getFullPathName());
  state->setProperty("directories", directories);
  const juce::var value(state);
  if (juce::JSON::toString(value).getNumBytesAsUTF8() > static_cast<size_t>(maxCatalogBytes))
    return false;
  return writeJson(storage_.getChildFile("index.json"), value);
}

void PresetCatalog::refresh() {
  {
    const juce::ScopedLock lock(mutex_);
    requested_ = true;
  }
  startThread();
  notify();
}

void PresetCatalog::setRoot(const juce::File& root) {
  {
    const juce::ScopedLock lock(mutex_);
    if (root_ == root)
      return;
    root_ = root;
    incomplete_ = false;
    ++revision_;
    entries_.clear();
    directories_.clear();
    if (!loadSnapshot()) {
      entries_.clear();
      directories_.clear();
    }
  }
  sendChangeMessage();
  refresh();
}

void PresetCatalog::run() {
  while (!threadShouldExit()) {
    juce::File root;
    juce::uint64 revision;
    std::vector<Entry> previous;
    bool requested;
    {
      const juce::ScopedLock lock(mutex_);
      requested = requested_;
      requested_ = false;
      scanning_ = requested;
      root = root_;
      revision = revision_;
      previous = entries_;
    }
    if (!requested) {
      wait(-1);
      continue;
    }
    std::map<juce::String, Entry> cached;
    for (auto& entry : previous)
      cached.emplace(key(entry.file), std::move(entry));
    std::vector<Entry> found;
    juce::Array<juce::File> found_directories;
    bool incomplete = false;
    if (!root.isDirectory()) {
      const juce::ScopedLock lock(mutex_);
      error_ = true;
      scanning_ = false;
      sendChangeMessage();
      continue;
    }
    for (const auto& child : juce::RangedDirectoryIterator(root, true, "*",
      juce::File::findFilesAndDirectories, juce::File::FollowSymlinks::noCycles)) {
      if (threadShouldExit())
        return;
      const auto file = child.getFile();
      if (file.isDirectory()) {
        if (found_directories.size() < static_cast<int>(maxEntries))
          found_directories.add(file);
        else
          incomplete = true;
        continue;
      }
      if (!LoadSave::isSupportedPatchFile(file))
        continue;
      if (found.size() == maxEntries) {
        incomplete = true;
        break;
      }
      Entry entry;
      const auto cachedEntry = cached.find(key(file));
      if (cachedEntry != cached.end() && cachedEntry->second.size == file.getSize()
          && cachedEntry->second.modified == file.getLastModificationTime().toMilliseconds())
        entry = cachedEntry->second;
      else if (!readEntry(file, entry)) {
        entry.file = file;
        incomplete = true;
      }
      found.push_back(std::move(entry));
    }
    {
      const juce::ScopedLock lock(mutex_);
      if (revision != revision_) {
        requested_ = true;
        continue;
      }
      entries_ = std::move(found);
      directories_ = std::move(found_directories);
      FileSorterAscending sorter;
      directories_.sort(sorter);
      sortEntries();
      incomplete_ = incomplete;
      const bool saved = persist();
      error_ = !saved;
      scanning_ = false;
    }
    sendChangeMessage();
  }
}

void PresetCatalog::update(const juce::File& file) {
  juce::Array<juce::File> files;
  files.add(file);
  update(files);
}

void PresetCatalog::update(const juce::Array<juce::File>& files) {
  std::vector<Entry> incoming;
  bool unreadable = false;
  for (const auto& file : files) {
    Entry entry;
    if (readEntry(file, entry))
      incoming.push_back(std::move(entry));
    else
      unreadable = true;
    if (incoming.size() == maxEntries)
      break;
  }
  {
    const juce::ScopedLock lock(mutex_);
    ++revision_;
    incomplete_ = incomplete_ || unreadable || files.size() > static_cast<int>(maxEntries);
    bool changed = false;
    for (const auto& entry : incoming) {
      auto existing = std::find_if(entries_.begin(), entries_.end(), [&entry](const Entry& value) {
        return key(value.file) == key(entry.file);
      });
      if (existing != entries_.end())
        *existing = entry;
      else if (entry.file.isAChildOf(root_) && entries_.size() < maxEntries)
        entries_.push_back(entry);
      else {
        if (entry.file.isAChildOf(root_))
          incomplete_ = true;
        continue;
      }
      addDirectories(entry.file.getParentDirectory());
      changed = true;
    }
    if (!changed) {
      sendChangeMessage();
      return;
    }
    sortEntries();
    error_ = !persist();
  }
  sendChangeMessage();
}

bool PresetCatalog::remove(const juce::File& file) {
  const bool favoritesSaved = changeFavoritePaths(file, {});
  {
    const juce::ScopedLock lock(mutex_);
    ++revision_;
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(), [&file](const Entry& entry) {
      return entry.file == file || entry.file.isAChildOf(file);
    }), entries_.end());
    for (int index = directories_.size(); --index >= 0;)
      if (directories_[index] == file || directories_[index].isAChildOf(file))
        directories_.remove(index);
    error_ = !persist() || !favoritesSaved;
  }
  sendChangeMessage();
  return !hasError();
}

bool PresetCatalog::moved(const juce::File& previous, const juce::File& next) {
  Entry replacement;
  const bool readable = readEntry(next, replacement);
  const bool favoritesSaved = changeFavoritePaths(previous, next);
  bool saved;
  {
    const juce::ScopedLock lock(mutex_);
    ++revision_;
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(), [&previous](const Entry& entry) {
      return entry.file == previous;
    }), entries_.end());
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(), [&next](const Entry& entry) {
      return entry.file == next;
    }), entries_.end());
    if (next.isAChildOf(root_) && entries_.size() < maxEntries) {
      replacement.file = next;
      entries_.push_back(std::move(replacement));
      addDirectories(next.getParentDirectory());
    }
    sortEntries();
    saved = persist();
    error_ = !saved || !favoritesSaved || !readable;
  }
  sendChangeMessage();
  return saved && favoritesSaved && readable;
}

bool PresetCatalog::hasError() const {
  const juce::ScopedLock lock(mutex_);
  return error_ || incomplete_ || favorites_error_;
}

bool PresetCatalog::isRefreshing() const {
  const juce::ScopedLock lock(mutex_);
  return requested_ || scanning_;
}

bool PresetCatalog::matches(const Entry& entry, const juce::String& search,
                            const juce::StringArray& tags) {
  for (const auto& tag : tags)
    if (!entry.tags.contains(tag))
      return false;
  const auto text = search.trim();
  return text.isEmpty() || entry.file.getFileNameWithoutExtension().containsIgnoreCase(text)
      || entry.author.containsIgnoreCase(text) || entry.license.containsIgnoreCase(text)
      || entry.comment.containsIgnoreCase(text) || entry.tags.joinIntoString(" ").containsIgnoreCase(text);
}