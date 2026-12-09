/* Copyright 2025 Marc Scheffer
 *
 * helmBoy is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 *
 * This work is based on bepzi's Helm project, <https://github.com/bepzi/helm>,
 * itself based on Matt Tytel's Helm <https://tytel.org/helm/>
 *
 * helmBoy is distributedin the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with helmBoy.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "patch_browser.h"

#include "colors.h"
#include "../editor_components/patch_selector.h"
#include "browser_look_and_feel.h"
#include "fonts.h"
#include "helmBoy_common.h"
#include "load_save.h"
#include "synth_gui_interface.h"
#include <algorithm>

#define BANKS_WIDTH_PERCENT 0.23
#define FOLDERS_WIDTH_PERCENT 0.2
#define PATCHES_WIDTH_PERCENT 0.285
#define PATCH_INFO_WIDTH_PERCENT 0.285
#define TEXT_PADDING 4.0f
#define LINUX_SYSTEM_PATCH_DIRECTORY "/usr/share/helmBoy/patches"
#define LINUX_USER_PATCH_DIRECTORY "~/.helmBoy/User Patches"
#define BROWSING_HEIGHT 430.0f
#define BROWSE_PADDING 8.0f
#define BUTTON_HEIGHT 30.0f

/**
 * @file patch_browser.cpp
 * @brief Implementation of the PatchBrowser overlay used to load and manage patches.
 */


namespace {
  Array<File> getSelectedFolders(ListBox* view, FileListBoxModel* model) {
    SparseSet<int> selected_rows = view->getSelectedRows();

    Array<File> selected_folders;
    for (int i = 0; i < selected_rows.size(); ++i)
      selected_folders.add(model->getFileAtRow(selected_rows[i]));

    return selected_folders;
  }

  Array<File> getFoldersToScan(ListBox* view, FileListBoxModel* model) {
    if (view->getSelectedRows().size())
      return getSelectedFolders(view, model);

    return model->getAllFiles();
  }

  void setSelectedRows(ListBox* view, FileListBoxModel* model, Array<File> selected) {
    view->deselectAllRows();
    for (const auto& file : selected) {
      const int row = model->getIndexOfFile(file);
      if (row >= 0)
        view->selectRow(row, true, false);
    }
  }

} // namespace

PatchBrowser::PatchBrowser() : Overlay("patch_browser") {
  listener_ = nullptr;
  save_section_ = nullptr;
  delete_section_ = nullptr;

  banks_model_ = std::make_unique<FileListBoxModel>();
  banks_model_->setListener(this);

  banks_view_ = std::make_unique<ListBox>("banks", banks_model_.get());
  banks_view_->setMultipleSelectionEnabled(true);
  banks_view_->setClickingTogglesRowSelection(true);
  banks_view_->updateContent();
  addAndMakeVisible(banks_view_.get());

  folders_model_ = std::make_unique<FileListBoxModel>();
  folders_model_->setListener(this);

  folders_view_ = std::make_unique<ListBox>("folders", folders_model_.get());
  folders_view_->setMultipleSelectionEnabled(true);
  folders_view_->setClickingTogglesRowSelection(true);
  folders_view_->updateContent();
  addAndMakeVisible(folders_view_.get());

  patches_model_ = std::make_unique<FileListBoxModel>();
  patches_model_->setListener(this);

  patches_view_ = std::make_unique<ListBox>("patches", patches_model_.get());
  patches_view_->setMultipleSelectionEnabled(true);
  patches_view_->updateContent();
  addAndMakeVisible(patches_view_.get());

  banks_view_->setColour(ListBox::backgroundColourId, Colour(Colors::Color_ff323232));
  folders_view_->setColour(ListBox::backgroundColourId, Colour(Colors::Color_ff323232));
  patches_view_->setColour(ListBox::backgroundColourId, Colour(Colors::Color_ff323232));

  search_box_ = std::make_unique<TextEditor>("Search");
  search_box_->addListener(this);
  search_box_->setSelectAllWhenFocused(true);
  search_box_->setTextToShowWhenEmpty(TRANS("Search"), Colour(Colors::Color_ff777777));
  search_box_->setFont(Fonts::instance()->proportional_light().withPointHeight(16.0f));
  search_box_->setColour(CaretComponent::caretColourId, Colour(Colors::Color_ff888888));
  search_box_->setColour(TextEditor::textColourId, Colour(Colors::Color_ffcccccc));
  search_box_->setColour(TextEditor::highlightedTextColourId, Colour(Colors::Color_ffcccccc));
  search_box_->setColour(TextEditor::highlightColourId, Colour(Colors::Color_ff888888));
  search_box_->setColour(TextEditor::backgroundColourId, Colour(Colors::Color_ff323232));
  search_box_->setColour(TextEditor::outlineColourId, Colour(Colors::Color_ff888888));
  search_box_->setColour(TextEditor::focusedOutlineColourId, Colour(Colors::Color_ff888888));
  addAndMakeVisible(search_box_.get());

  tags_view_ = std::make_unique<ListBox>("Tags", this);
  tags_view_->setMultipleSelectionEnabled(true);
  tags_view_->setClickingTogglesRowSelection(true);
  tags_view_->setColour(ListBox::backgroundColourId, Colour(Colors::Color_ff323232));
  tags_view_->setTitle(TRANS("Filter by tags"));
  addAndMakeVisible(tags_view_.get());

  tag_editor_.setTextToShowWhenEmpty(TRANS("Tags, separated by commas"), Colours::grey);
  tag_editor_.setTitle(TRANS("Selected preset tags"));
  tag_editor_.setTooltip(TRANS("Edit or create shared tags for the selected preset"));
  tag_editor_.setInputRestrictions(2048);
  addAndMakeVisible(tag_editor_);

  comment_view_.setMultiLine(true, true);
  comment_view_.setReadOnly(true);
  comment_view_.setScrollbarsShown(true);
  comment_view_.setTitle(TRANS("Comments"));
  comment_view_.setTextToShowWhenEmpty(TRANS("No comments"), Colours::grey);
  addAndMakeVisible(comment_view_);

  for (auto* editor : { search_box_.get(), &tag_editor_, &comment_view_ }) {
    editor->setColour(TextEditor::backgroundColourId, Colors::background);
    editor->setColour(TextEditor::textColourId, Colors::control_label_text);
    editor->setColour(TextEditor::highlightedTextColourId, Colors::control_label_text);
    editor->setColour(TextEditor::highlightColourId, Colour(Colors::tab_body));
    editor->setColour(CaretComponent::caretColourId, Colors::control_label_text);
    editor->setColour(TextEditor::outlineColourId, Colors::background);
    editor->setColour(TextEditor::focusedOutlineColourId, Colors::control_label_text);
  }
  for (auto* button : { &apply_tags_button_,
                        &clear_tags_button_,
                        &refresh_button_,
                        &favorites_only_,
                        &save_as_button_,
                        &move_rename_patch_button_,
                        &delete_patch_button_,
                        &import_bank_button_,
                        &export_bank_button_,
                        &preset_root_button_,
                        &hide_button_,
                        &done_button_}) {
    button->addListener(this);
    addAndMakeVisible(button);
  }
  favorites_only_.addListener(this);
  favorites_only_.setTooltip(TRANS("Show only locally favorited presets"));
  favorites_only_.setColour(ToggleButton::textColourId, Colors::control_label_text);
  favorites_only_.setColour(ToggleButton::tickColourId, Colour(Colors::Color_ffffd740));
  favorites_only_.setClickingTogglesState(true);
  addAndMakeVisible(favorites_only_);

  favorite_status_.setTitle(TRANS("Favorite status of selected preset"));
  favorite_status_.setJustificationType(Justification::centred);
  favorite_status_.setInterceptsMouseClicks(false, false);
  addChildComponent(favorite_status_);

  catalog_status_.setFont(Fonts::instance()->monospace().withPointHeight(11.0f));
  catalog_status_.setColour(Label::textColourId, Colours::yellow);
  addAndMakeVisible(catalog_status_);
  PresetCatalog::instance().addChangeListener(this);

  cc_license_link_ = std::make_unique<HyperlinkButton>("CC-BY",
                                         URL("https://creativecommons.org/licenses/by/4.0/"));
  cc_license_link_->setFont(Fonts::instance()->monospace().withPointHeight(12.0f),
                            false, Justification::centredLeft);
  cc_license_link_->setColour(HyperlinkButton::textColourId, Colour(Colors::Color_ffffd740));
  addAndMakeVisible(cc_license_link_.get());

  gpl_license_link_ = std::make_unique<HyperlinkButton>("GPL-3",
                                          URL("http://www.gnu.org/licenses/gpl-3.0.en.html"));
  gpl_license_link_->setFont(Fonts::instance()->monospace().withPointHeight(12.0f),
                             false, Justification::centredLeft);
  gpl_license_link_->setColour(HyperlinkButton::textColourId, Colour(Colors::Color_ffffd740));
  addAndMakeVisible(gpl_license_link_.get());

  addKeyListener(this);
}

PatchBrowser::~PatchBrowser() {
  PresetCatalog::instance().removeChangeListener(this);
  file_chooser_.reset();
}

void PatchBrowser::paint(Graphics& g) {
  g.fillAll(Colors::overlay_screen);
  g.setColour(Colour(Colors::Color_ff111111));
  g.fillRect(0.0f, 0.0f, 1.0f * getWidth(), size_ratio_ * BROWSING_HEIGHT);

  g.setColour(Colors::background);
  float info_width = getPatchInfoWidth();
  Rectangle<int> data_rect(getWidth() - info_width - BROWSE_PADDING, BROWSE_PADDING,
                           info_width, size_ratio_ * BROWSING_HEIGHT - 2.0f * BROWSE_PADDING);
  g.fillRect(data_rect);

  if (isPatchSelected()) {
    float data_x = data_rect.getX();
    float division = size_ratio_ * 90.0f;
    float buffer = size_ratio_ * 20.0f;

    g.setFont(Fonts::instance()->proportional_light().withPointHeight(size_ratio_ * 14.0f));
    g.setColour(Colour(Colors::Color_ff888888));

    g.fillRect(data_x + division + buffer / 2.0f, BROWSE_PADDING + size_ratio_ * 70.0f,
           1.0f, size_ratio_ * 120.0f);

    g.drawText(TRANS("AUTHOR"),
               data_x, BROWSE_PADDING + size_ratio_ * 80.0f, division, size_ratio_ * 20.0f,
               Justification::centredRight, false);
    g.drawText(TRANS("BANK"),
               data_x, BROWSE_PADDING + size_ratio_ * 120.0f, division, size_ratio_ * 20.0f,
               Justification::centredRight, false);
    g.drawText(TRANS("LICENSE"),
               data_x, BROWSE_PADDING + size_ratio_ * 160.0f, division, size_ratio_ * 20.0f,
               Justification::centredRight, false);

    g.setFont(Fonts::instance()->monospace().withPointHeight(size_ratio_ * 16.0f));
    g.setColour(Colors::audio);

    File selected_patch = getSelectedPatch();
    g.drawFittedText(selected_patch.getFileNameWithoutExtension(),
                     data_x + 2.0f * BROWSE_PADDING, 4.0f * BROWSE_PADDING,
                     info_width - 2.0f * BROWSE_PADDING, 20.0f,
                     Justification::centred, true);

    g.setFont(Fonts::instance()->monospace().withPointHeight(size_ratio_ * 12.0f));
    g.setColour(Colors::control_label_text);

    float data_width = info_width - division - buffer - 2.0f * BROWSE_PADDING;
    g.drawText(author_,
               data_x + division + buffer, BROWSE_PADDING + size_ratio_ * 80.0f, data_width, size_ratio_ * 20.0f,
               Justification::centredLeft, true);
    g.drawText(selected_patch.getParentDirectory().getParentDirectory().getFileName(),
               data_x + division + buffer, BROWSE_PADDING + size_ratio_ * 120.0f, data_width, size_ratio_ * 20.0f,
               Justification::centredLeft, true);
  }
}

void PatchBrowser::resized() {
  float start_x = BROWSE_PADDING;
  int button_padding = BROWSE_PADDING / 2;
  const int button_height = jmax(18, roundToInt(size_ratio_ * BUTTON_HEIGHT));

  int banks_width = getBanksWidth();
  int folders_width = getFoldersWidth();
  int patches_width = getPatchesWidth();
  float height = size_ratio_ * BROWSING_HEIGHT - 2.0f * BROWSE_PADDING;
  float height_with_buttons = height - 2 * button_height - 2 * button_padding;
  float search_box_height = jmax(18.0f, size_ratio_ * 28.0f);

  int import_export_width = (banks_width - button_padding) / 2.0f;
  banks_view_->setBounds(start_x, BROWSE_PADDING, banks_width, height_with_buttons);
  import_bank_button_.setBounds(start_x, banks_view_->getBottom() + button_padding,
                                 import_export_width, button_height);
  export_bank_button_.setBounds(start_x + banks_width - import_export_width,
                                 banks_view_->getBottom() + button_padding,
                                 import_export_width, button_height);
  preset_root_button_.setBounds(start_x,
                                 import_bank_button_.getBottom() + button_padding,
                                 banks_width, button_height);
  const int folder_x = banks_view_->getRight() + BROWSE_PADDING;
  folders_view_->setBounds(folder_x, BROWSE_PADDING, folders_width,
                 jmax(40, static_cast<int>(height * 0.43f)));
  const int tag_top = folders_view_->getBottom() + button_padding;
  clear_tags_button_.setBounds(folder_x, tag_top, folders_width, button_height);
  const int editor_top = BROWSE_PADDING + height - 2 * button_height - button_padding;
  tags_view_->setBounds(folder_x, clear_tags_button_.getBottom() + button_padding,
      folders_width, jmax(20, editor_top - clear_tags_button_.getBottom() - 2 * button_padding));
  tag_editor_.setBounds(folder_x, editor_top, folders_width, button_height);
  apply_tags_button_.setBounds(folder_x, tag_editor_.getBottom() + button_padding,
      folders_width, button_height);

  float patches_x = folders_view_->getRight() + BROWSE_PADDING;
  search_box_->setBounds(patches_x, BROWSE_PADDING, patches_width, search_box_height);
  favorites_only_.setBounds(roundToInt(patches_x), search_box_->getBottom(), patches_width, button_height);
  patches_view_->setBounds(roundToInt(patches_x), favorites_only_.getBottom(),
      patches_width, jmax(0, roundToInt(height_with_buttons - search_box_height) - button_height));

  float button_width = (patches_width - button_padding) / 2.0f;
  save_as_button_.setBounds(patches_view_->getX(), patches_view_->getBottom() + button_padding,
                             button_width, button_height);
  delete_patch_button_.setBounds(patches_view_->getRight() - button_width,
                                  patches_view_->getBottom() + button_padding,
                                  button_width, button_height);
  move_rename_patch_button_.setBounds(patches_view_->getX(),
                                       save_as_button_.getBottom() + button_padding,
                                       patches_width, button_height);

  float data_x = patches_view_->getRight() + BROWSE_PADDING;
  float division = size_ratio_ * 90.0f;
  float buffer = size_ratio_ * 20.0f;
  cc_license_link_->setBounds(data_x + division + buffer, BROWSE_PADDING + size_ratio_ * 160.0f,
                              200.0f, size_ratio_ * 20.0f);
  gpl_license_link_->setBounds(data_x + division + buffer, BROWSE_PADDING + size_ratio_ * 160.0f,
                               200.0f, size_ratio_ * 20.0f);

  hide_button_.setBounds(getWidth() - 21 - BROWSE_PADDING, BROWSE_PADDING, 20, 20);
  const int detail_x = roundToInt(data_x) + static_cast<int>(BROWSE_PADDING);
  const int detail_width = jmax(0, getWidth() - detail_x - static_cast<int>(BROWSE_PADDING));
  const int footer_y = roundToInt(size_ratio_ * BROWSING_HEIGHT) - static_cast<int>(BROWSE_PADDING) - button_height;
  const int footer_button_width = jmax(0, (detail_width - button_padding) / 2);
  done_button_.setBounds(detail_x, footer_y, footer_button_width, button_height);
  refresh_button_.setBounds(done_button_.getRight() + button_padding, footer_y,
      jmax(0, detail_width - footer_button_width - button_padding), button_height);

  const int status_height = jmax(12, roundToInt(size_ratio_ * 16.0f));
  catalog_status_.setBounds(detail_x, footer_y - status_height - button_padding, detail_width, status_height);
  favorite_status_.setFont(Fonts::instance()->monospace().withPointHeight(size_ratio_ * 12.0f));
  favorite_status_.setBounds(detail_x, static_cast<int>(BROWSE_PADDING) + roundToInt(size_ratio_ * 54.0f),
      detail_width, jmax(12, roundToInt(size_ratio_ * 18.0f)));
  const int license_height = jmax(10, roundToInt(size_ratio_ * 20.0f));
  const int license_width = jmax(0, getWidth() - cc_license_link_->getX() - static_cast<int>(BROWSE_PADDING));
  cc_license_link_->setSize(license_width, license_height);
  gpl_license_link_->setSize(license_width, license_height);
  const int comment_top = static_cast<int>(BROWSE_PADDING) + roundToInt(size_ratio_ * 190.0f);
  const auto metadata_font = Fonts::instance()->monospace().withPointHeight(size_ratio_ * 12.0f);
  comment_view_.setFont(metadata_font);
  tag_editor_.setFont(metadata_font);
  comment_view_.setBounds(detail_x, comment_top, detail_width,
      jmax(0, catalog_status_.getY() - button_padding - comment_top));
}

void PatchBrowser::visibilityChanged() {
  Overlay::visibilityChanged();
  if (isVisible()) {
    ensureInitialScan();
    favorite_paths_ = PresetCatalog::instance().favorites();
    scanAll();
    search_box_->setText("");
    search_box_->grabKeyboardFocus();

    bool is_cc = license_.contains("creativecommons");
    cc_license_link_->setVisible(isPatchSelected() & is_cc);
    gpl_license_link_->setVisible(isPatchSelected() && !is_cc);

  }
}

void PatchBrowser::selectedFilesChanged(FileListBoxModel* model) {
  if (suppress_model_notifications_)
    return;

  if (model == banks_model_.get()) {
    scanFolders();
  }
  if (model == banks_model_.get() || model == folders_model_.get())
    scanPatches();
  else if (model == patches_model_.get()) {
    SparseSet<int> selected_rows = patches_view_->getSelectedRows();
    delete_patch_button_.setEnabled(selected_rows.size() == 1);
    move_rename_patch_button_.setEnabled(selected_rows.size() == 1);

    if (selected_rows.size() == 1) {
      external_patch_ = File();
      File patch = patches_model_->getFileAtRow(selected_rows[0]);
      setPatchInfo(patch);

      if (listener_)
        listener_->newPatchSelected(patch);
    }
    else {
      author_.clear();
      license_.clear();
      tag_editor_.clear();
      comment_view_.clear();
      favorite_status_.setVisible(false);
      apply_tags_button_.setEnabled(false);
      cc_license_link_->setVisible(false);
      gpl_license_link_->setVisible(false);
    }
    repaint();
  }
  updateExportButtonState();
}

void PatchBrowser::fileDoubleClicked(FileListBoxModel* model, int row_number) {
  if (model != patches_model_.get() || row_number < 0 ||
      row_number >= patches_model_->getNumRows())
    return;

  patches_view_->selectRow(row_number);
  loadSelectedPatch();
}

void PatchBrowser::textEditorTextChanged(TextEditor& editor) {
  if (&editor == search_box_.get())
    scanPatches();
}

void PatchBrowser::textEditorEscapeKeyPressed(TextEditor& editor) {
  if (isVisible())
    setVisible(false);
}

void PatchBrowser::fileSaved(File saved_file) {
  PresetCatalog::instance().update(saved_file);
  patches_view_->deselectAllRows();
  folders_view_->deselectAllRows();
  banks_view_->deselectAllRows();
  scanAll();
  int index = patches_model_->getIndexOfFile(saved_file);
  patches_view_->selectRow(index);
}

void PatchBrowser::fileDeleted(File saved_file) {
  if (!PresetCatalog::instance().remove(saved_file))
    AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon, TRANS("Library Update"),
        TRANS("The file was deleted, but the local library could not be fully updated. Refresh the library."));
  if (auto* parent = findParentComponentOfClass<SynthGuiInterface>()) {
    SynthBase* synth = parent->getSynth();
    const auto active = synth->getActiveFile();
    if (active == saved_file || active.isAChildOf(saved_file))
      synth->clearActiveFile();
  }
  scanAll();
}

void PatchBrowser::buttonClicked(Button* clicked_button) {
  if (clicked_button == &apply_tags_button_)
    applyTags();
  else if (clicked_button == &clear_tags_button_) {
    {
      ScopedValueSetter<bool> suppress(suppress_model_notifications_, true);
      tags_view_->deselectAllRows();
    }
    selected_tags_.clear();
    scanPatches();
  }
  else if (clicked_button == &favorites_only_) {
    favorite_paths_ = PresetCatalog::instance().favorites();
    scanPatches();
  }
  else if (clicked_button == &refresh_button_) {
    favorite_paths_ = PresetCatalog::instance().favorites();
    catalog_status_.setText(TRANS("Refreshing..."), dontSendNotification);
    PresetCatalog::instance().refresh();
  }
  else if (clicked_button == &save_as_button_ && save_section_)
    save_section_->setVisible(true);
  else if (clicked_button == &delete_patch_button_ && delete_section_) {
    File selected_patch = getSelectedPatch();
    if (selected_patch.exists()) {
      delete_section_->setFileToDelete(selected_patch);
      delete_section_->setVisible(true);
    }
  }
  else if (clicked_button == &move_rename_patch_button_) {
    File selected_patch = getSelectedPatch();
    if (!selected_patch.existsAsFile())
      return;

    String source_extension = selected_patch.getFileExtension();
    String destination_extension = source_extension;
    if (source_extension.equalsIgnoreCase(".helm"))
      destination_extension = ".helmboy";

    file_chooser_ = std::make_unique<FileChooser>(TRANS("Move / Rename Patch"),
                                                selected_patch,
                                                "*" + destination_extension);

    file_chooser_->launchAsync(FileBrowserComponent::saveMode |
                         FileBrowserComponent::canSelectFiles |
                         FileBrowserComponent::warnAboutOverwriting,
                         [safe_browser = Component::SafePointer<PatchBrowser>(this), selected_patch, destination_extension](const FileChooser& fc) {
                           auto* browser = safe_browser.getComponent();
                           if (browser == nullptr)
                             return;
                           File target = fc.getResult();
                           if (target == File())
                             return;

                           if (target.getFileExtension().isEmpty())
                             target = target.withFileExtension(destination_extension);

                           if (target == selected_patch)
                             return;

                           if (!selected_patch.moveFileTo(target)) {
                             AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,
                                                              TRANS("Move / Rename Failed"),
                                                              TRANS("Unable to move or rename the selected patch."));
                             return;
                           }

                           if (!PresetCatalog::instance().moved(selected_patch, target))
                             AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,
                                 TRANS("Library Update"), TRANS("The preset moved, but local favorites could not be updated. Refresh the library."));

                           if (auto* parent = browser->findParentComponentOfClass<SynthGuiInterface>())
                             parent->getSynth()->updateActiveFilePath(selected_patch, target);

                           if (browser->external_patch_ == selected_patch)
                             browser->external_patch_ = target;

                           browser->banks_view_->deselectAllRows();
                           browser->folders_view_->deselectAllRows();
                           browser->patches_view_->deselectAllRows();
                           browser->scanAll();

                           int target_index = browser->patches_model_->getIndexOfFile(target);
                           if (target_index >= 0)
                             browser->patches_view_->selectRow(target_index);
                         });
  }
  else if (clicked_button == &done_button_)
    loadSelectedPatch();
  else if (clicked_button == &hide_button_)
  {
    setVisible(false);
    if (selector_)
      selector_->ensureBrowseButtonIsBrowse();
  }
  else if (clicked_button == &import_bank_button_) {
    LoadSave::importBank([safe_browser = Component::SafePointer<PatchBrowser>(this)]() {
      if (auto* browser = safe_browser.getComponent()) {
        browser->scanAll();
        browser->updateExportButtonState();
      }
    });
  }
  else if (clicked_button == &export_bank_button_) {
    Array<File> selected_items = getSelectedFolders(folders_view_.get(), folders_model_.get());
    selected_items.addArray(getSelectedFolders(patches_view_.get(), patches_model_.get()));

    if (selected_items.isEmpty())
      selected_items = getSelectedFolders(banks_view_.get(), banks_model_.get());
    if (!selected_items.isEmpty())
      LoadSave::exportBank(std::move(selected_items));
  }
  else if (clicked_button == &preset_root_button_) {
    file_chooser_ = std::make_unique<FileChooser>(TRANS("Choose Preset Root Folder"),
                                                LoadSave::getBankDirectory());
    file_chooser_->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                         [safe_browser = Component::SafePointer<PatchBrowser>(this)](const FileChooser& fc) {
                           auto* browser = safe_browser.getComponent();
                           if (browser == nullptr)
                             return;
                           File selected = fc.getResult();
                           if (selected == File())
                             return;

                           ScopedValueSetter<bool> lock_notifications(browser->suppress_model_notifications_, true);
                           LoadSave::saveCustomPatchRootDirectory(selected);
                           if (LoadSave::getCustomPatchRootDirectory() != selected) {
                             AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,
                                 TRANS("Preset Root Unchanged"), TRANS("Unable to persist the selected preset root."));
                             return;
                           }
                           PresetCatalog::instance().setRoot(selected);
                           browser->search_box_->setText("", false);
                           browser->folders_model_->setShowRelativeDirectoryPaths(true, LoadSave::getBankDirectory());
                           browser->banks_view_->deselectAllRows();
                           browser->folders_view_->deselectAllRows();
                           browser->patches_view_->deselectAllRows();
                           browser->scanAll();
                         });
  }
}

void PatchBrowser::loadSelectedPatch() {
  File patch_to_load;
  SparseSet<int> selected_rows = patches_view_->getSelectedRows();
  if (selected_rows.size())
    patch_to_load = patches_model_->getFileAtRow(selected_rows[0]);

  setVisible(false);
  if (selector_)
    selector_->ensureBrowseButtonIsBrowse();

  if (patch_to_load.exists()) {
    if (loadFromFile(patch_to_load))
      external_patch_ = patch_to_load;
  }
}

bool PatchBrowser::keyPressed(const KeyPress &key, Component *origin) {
  if (key.getKeyCode() == KeyPress::escapeKey && isVisible()) {
    setVisible(false);
    return true;
  }
  return search_box_->hasKeyboardFocus(true);
}

bool PatchBrowser::keyStateChanged(bool is_key_down, Component *origin) {
  if (is_key_down)
    return search_box_->hasKeyboardFocus(true);
  return false;
}

void PatchBrowser::mouseUp(const MouseEvent& e) {
  if (e.getPosition().y > size_ratio_ * BROWSING_HEIGHT)
    setVisible(false);
}

bool PatchBrowser::isPatchSelected() {
  return patches_view_->getSelectedRows().size() == 1
      || (patches_view_->getSelectedRows().size() == 0 && external_patch_.existsAsFile());
}

File PatchBrowser::getSelectedPatch() {
  SparseSet<int> selected_rows = patches_view_->getSelectedRows();
  if (selected_rows.size() == 1)
    return patches_model_->getFileAtRow(selected_rows[0]);
  if (selected_rows.size() == 0 && external_patch_.existsAsFile())
    return external_patch_;
  return File();
}

void PatchBrowser::jumpToPatch(int indices) {
  ensureInitialScan();
  static const FileSorterAscending file_sorter;

  File parent = external_patch_.getParentDirectory();
  if (parent.exists()) {
    Array<File> patches;
    LoadSave::findPatchFiles(parent, patches, false);
    patches.sort(file_sorter);
    if (patches.isEmpty())
      return;
    int index = patches.indexOf(external_patch_);
    index = (index + indices + patches.size()) % patches.size();

    File new_patch = patches[index];
    if (loadFromFile(new_patch))
      externalPatchLoaded(new_patch);
  }
  else {
    SparseSet<int> selected_rows = patches_view_->getSelectedRows();
    if (selected_rows.size()) {
      int num_rows = patches_model_->getNumRows();
      if (num_rows == 0)
        return;
      int row = (selected_rows[0] + indices + num_rows) % num_rows;
      patches_view_->selectRow(row);
    }
    else
      patches_view_->selectRow(0);
  }
}

void PatchBrowser::loadPrevPatch() {
  jumpToPatch(-1);
}

void PatchBrowser::loadNextPatch() {
  jumpToPatch(1);
}

void PatchBrowser::externalPatchLoaded(File file) {
  external_patch_ = file;
  patches_view_->deselectAllRows();
  setPatchInfo(file);
  if (selector_ != nullptr)
    selector_->refreshPresetState();
}

bool PatchBrowser::loadFromFile(File& patch, bool discard_metadata) {
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent == nullptr)
    return false;

  SynthBase* synth = parent->getSynth();
  if (!discard_metadata && synth->hasUnsavedPresetMetadata()) {
    const auto revision = synth->getPresetStateRevision();
    const auto options = MessageBoxOptions().withIconType(AlertWindow::QuestionIcon)
        .withTitle(TRANS("Unsaved Metadata"))
        .withMessage(TRANS("Discard unsaved tags/comments and load another patch? Cancel to save first."))
        .withButton(MessageBoxButtonOptions(TRANS("Discard"), 1).withRole(MessageBoxButtonRole::destroy))
        .withButton(MessageBoxButtonOptions(TRANS("Cancel"), 0).withRole(MessageBoxButtonRole::cancel));
    SafePointer<PatchBrowser> safe(this);
    AlertWindow::showAsync(options, [safe, patch, revision](int result) mutable {
      if (auto* browser = safe.getComponent()) {
        auto* gui = browser->findParentComponentOfClass<SynthGuiInterface>();
        if (result == 1 && gui != nullptr && gui->getSynth()->getPresetStateRevision() == revision
            && browser->loadFromFile(patch, true))
          browser->externalPatchLoaded(patch);
      }
    });
    return false;
  }
  if (synth->loadFromFile(patch)) {
    setPatchInfo(patch);
    synth->setPatchName(patch.getFileNameWithoutExtension());
    synth->setFolderName(patch.getParentDirectory().getFileName());
    synth->setAuthor(author_);
    return true;
  }
  return false;
}

void PatchBrowser::setPatchInfo(File& patch) {
  author_.clear();
  license_.clear();
  tag_editor_.clear();
  comment_view_.clear();
  favorite_status_.setVisible(patch != File());
  const bool favorite = patch != File() && favorite_paths_.contains(PresetCatalog::key(patch));
  favorite_status_.setText(favorite ? TRANS("Favorite") : TRANS("Not favorite"), dontSendNotification);
  favorite_status_.setColour(Label::textColourId,
      favorite ? Colour(Colors::Color_ffffd740) : Colors::control_label_text);
  apply_tags_button_.setEnabled(false);
  cc_license_link_->setVisible(false);
  gpl_license_link_->setVisible(false);
  PresetCatalog::Entry metadata;
  const auto cached = std::find_if(catalog_entries_.begin(), catalog_entries_.end(),
      [&patch](const PresetCatalog::Entry& entry) { return entry.file == patch; });
  const bool available = cached != catalog_entries_.end();
  if (available)
    metadata = *cached;
  if (available || (patch != File() && PresetCatalog::readEntry(patch, metadata))) {
    author_ = metadata.author;
    license_ = metadata.license;
    tag_editor_.setText(metadata.tags.joinIntoString(", "), false);
    comment_view_.setText(metadata.comment, false);
    apply_tags_button_.setEnabled(patch.hasWriteAccess());

    if (auto* parent = findParentComponentOfClass<SynthGuiInterface>()) {
      if (parent->getSynth()->getActiveFile() == patch) {
        tag_editor_.setText(parent->getSynth()->getPresetTags().joinIntoString(", "), false);
        comment_view_.setText(parent->getSynth()->getPresetComment(), false);
      }
    }

    bool is_cc = license_.contains("creativecommons");
    cc_license_link_->setVisible(is_cc);
    gpl_license_link_->setVisible(!is_cc);
  }
}

void PatchBrowser::setSaveSection(SaveSection* save_section) {
  save_section_ = save_section;
  save_section_->setListener(this);
}

void PatchBrowser::setDeleteSection(DeleteSection* delete_section) {
  delete_section_ = delete_section;
  delete_section_->addDeleteListener(this);
  banks_model_->setDeleteSection(delete_section);
  folders_model_->setDeleteSection(delete_section);
  patches_model_->setDeleteSection(delete_section);
}

void PatchBrowser::scanBanks() {
  Array<File> top_level;
  const auto root = LoadSave::getBankDirectory();
  for (const auto& directory : catalog_directories_) {
    File bank = directory;
    while (bank.isAChildOf(root) && bank.getParentDirectory() != root)
      bank = bank.getParentDirectory();
    if (bank != root)
      top_level.addIfNotAlreadyThere(bank);
  }
  FileSorterAscending sorter;
  top_level.sort(sorter);
  folders_model_->setShowRelativeDirectoryPaths(true, root);
  Array<File> banks_selected = getSelectedFolders(banks_view_.get(), banks_model_.get());

  ScopedValueSetter<bool> lock_notifications(suppress_model_notifications_, true);
  banks_model_->setFiles(top_level);
  banks_view_->updateContent();
  setSelectedRows(banks_view_.get(), banks_model_.get(), banks_selected);
}

void PatchBrowser::scanFolders() {
  Array<File> banks = getFoldersToScan(banks_view_.get(), banks_model_.get());
  if (banks_view_->getSelectedRows().size() == 0) {
    banks.clear();
    banks.add(LoadSave::getBankDirectory());
  }
  Array<File> folders_selected = getSelectedFolders(folders_view_.get(), folders_model_.get());

  ScopedValueSetter<bool> lock_notifications(suppress_model_notifications_, true);
  Array<File> folders;
  const auto root = LoadSave::getBankDirectory();
  for (const auto& folder : catalog_directories_)
    for (const auto& bank : banks)
      if (folder.isAChildOf(bank) || (bank != root && folder == bank))
        folders.addIfNotAlreadyThere(folder);
  FileSorterAscending sorter;
  folders.sort(sorter);
  folders_model_->setFiles(folders);
  folders_view_->updateContent();
  setSelectedRows(folders_view_.get(), folders_model_.get(), folders_selected);
}

void PatchBrowser::scanPatches() {
  File active;
  StringArray active_tags;
  String active_comment;
  if (auto* parent = findParentComponentOfClass<SynthGuiInterface>()) {
    active = parent->getSynth()->getActiveFile();
    active_tags = parent->getSynth()->getPresetTags();
    active_comment = parent->getSynth()->getPresetComment();
  }
  SparseSet<int> selected_folder_rows = folders_view_->getSelectedRows();
  Array<File> folders;
  if (selected_folder_rows.size())
    folders = getSelectedFolders(folders_view_.get(), folders_model_.get());
  else if (banks_view_->getSelectedRows().size() == 0)
    folders.add(LoadSave::getBankDirectory());
  else
    folders = getFoldersToScan(banks_view_.get(), banks_model_.get());

  Array<File> patches_selected = getSelectedFolders(patches_view_.get(), patches_model_.get());

  Array<File> matches;
  const String search = search_box_->getText().trim();
  for (const auto& entry : catalog_entries_) {
    PresetCatalog::Entry draft;
    const PresetCatalog::Entry* effective = &entry;
    if (entry.file == active) {
      draft = entry;
      draft.tags = active_tags;
      draft.comment = active_comment;
      effective = &draft;
    }
    bool in_folder = false;
    for (const auto& folder : folders)
      in_folder = in_folder || entry.file.isAChildOf(folder);
    if (in_folder && PresetCatalog::matches(*effective, search, selected_tags_)
        && (!favorites_only_.getToggleState() || favorite_paths_.contains(PresetCatalog::key(entry.file))))
      matches.add(entry.file);
  }
  ScopedValueSetter<bool> lock_notifications(suppress_model_notifications_, true);
  patches_view_->deselectAllRows();
  patches_model_->setFiles(matches);
  patches_model_->setFavoritePaths(favorite_paths_);
  patches_view_->updateContent();
  setSelectedRows(patches_view_.get(), patches_model_.get(), patches_selected);
  File selected = getSelectedPatch();
  if (patches_view_->getSelectedRows().size() != 1)
    selected = File();
  setPatchInfo(selected);
  const bool single = patches_view_->getSelectedRows().size() == 1;
  delete_patch_button_.setEnabled(single);
  move_rename_patch_button_.setEnabled(single);
  repaint();
}

void PatchBrowser::scanAll() {
  catalog_entries_ = PresetCatalog::instance().snapshot();
  catalog_directories_ = PresetCatalog::instance().directories();
  favorite_paths_ = PresetCatalog::instance().favorites();
  updateTags();
  scanBanks();
  scanFolders();
  scanPatches();
  initial_scan_done_ = true;
  catalog_status_.setText(PresetCatalog::instance().hasError()
      ? TRANS("Library incomplete: refresh/retry")
      : PresetCatalog::instance().isRefreshing() ? TRANS("Refreshing...") : String(), dontSendNotification);
}

int PatchBrowser::getNumRows() { return available_tags_.size(); }

void PatchBrowser::paintListBoxItem(int row, Graphics& graphics, int width, int height, bool selected) {
  if (!isPositiveAndBelow(row, available_tags_.size()))
    return;
  graphics.fillAll(selected ? Colour(Colors::tab_body) : Colour(Colors::background));
  graphics.setColour(selected ? Colors::audio : Colors::control_label_text);
  graphics.setFont(Fonts::instance()->monospace().withPointHeight(12.0f));
  graphics.drawText(available_tags_[row], 5, 0, width - 10, height, Justification::centredLeft);
}

void PatchBrowser::selectedRowsChanged(int) {
  if (suppress_model_notifications_)
    return;
  selected_tags_.clear();
  const auto rows = tags_view_->getSelectedRows();
  for (int index = 0; index < rows.size(); ++index)
    if (isPositiveAndBelow(rows[index], available_tags_.size()))
      selected_tags_.add(available_tags_[rows[index]]);
  scanPatches();
}

void PatchBrowser::updateTags() {
  ScopedValueSetter<bool> suppress(suppress_model_notifications_, true);
  tags_view_->deselectAllRows();
  available_tags_ = selected_tags_;
  File active;
  StringArray active_tags;
  if (auto* parent = findParentComponentOfClass<SynthGuiInterface>()) {
    active = parent->getSynth()->getActiveFile();
    active_tags = parent->getSynth()->getPresetTags();
  }
  for (const auto& entry : catalog_entries_)
    for (const auto& tag : entry.file == active ? active_tags : entry.tags)
      available_tags_.addIfNotAlreadyThere(tag);
  available_tags_.sort(true);
  tags_view_->updateContent();
  for (int row = 0; row < available_tags_.size(); ++row)
    if (selected_tags_.contains(available_tags_[row]))
      tags_view_->selectRow(row, true, false);
}

void PatchBrowser::changeListenerCallback(ChangeBroadcaster*) {
  if (initial_scan_done_)
    scanAll();
}

void PatchBrowser::refreshPatchInfo() {
  scanPatches();
  updateTags();
  File patch = patches_view_->getSelectedRows().size() == 1 ? getSelectedPatch() : File();
  setPatchInfo(patch);
}

void PatchBrowser::applyTags() {
  if (patches_view_->getSelectedRows().size() != 1)
    return;
  File patch = getSelectedPatch();
  const auto tags = StringArray::fromTokens(tag_editor_.getText(), ",", "");
  if (auto* parent = findParentComponentOfClass<SynthGuiInterface>()) {
    const auto revision = parent->getSynth()->getPresetStateRevision();
    if (parent->getSynth()->getActiveFile() == patch) {
      if (!parent->getSynth()->canEditPresetMetadata()) {
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon, TRANS("Tags Unavailable"),
            TRANS("The current patch uses an unsupported metadata version."));
        return;
      }
      if (!parent->getSynth()->setPresetTagsForRevision(tags, revision)) {
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon, TRANS("Patch Changed"),
            TRANS("The current patch changed and the tag edit was not applied."));
        return;
      }
      parent->notifyChange();
      refreshPatchInfo();
      return;
    }
  }
    const auto entry = std::find_if(catalog_entries_.begin(), catalog_entries_.end(),
      [&patch](const PresetCatalog::Entry& candidate) { return candidate.file == patch; });
  String error;
    if (entry == catalog_entries_.end()
      || !LoadSave::savePresetTags(patch, tags, entry->tags, error)) {
    AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon, TRANS("Tag Edit Failed"),
        error.isEmpty() ? TRANS("The selected preset is unavailable.") : error);
    return;
  }
  scanAll();
}

void PatchBrowser::updateExportButtonState() {
  const bool has_selection = banks_view_->getSelectedRows().size() > 0 ||
      folders_view_->getSelectedRows().size() > 0 ||
      patches_view_->getSelectedRows().size() > 0;
  export_bank_button_.setEnabled(has_selection);
}

void PatchBrowser::ensureInitialScan() {
  if (!initial_scan_done_)
    scanAll();
}

float PatchBrowser::getBanksWidth() {
  return (getWidth() - 5.0f * BROWSE_PADDING) * BANKS_WIDTH_PERCENT;
}

float PatchBrowser::getFoldersWidth() {
  return (getWidth() - 5.0f * BROWSE_PADDING) * FOLDERS_WIDTH_PERCENT;
}

float PatchBrowser::getPatchesWidth() {
  return (getWidth() - 5.0f * BROWSE_PADDING) * PATCHES_WIDTH_PERCENT;
}

float PatchBrowser::getPatchInfoWidth() {
  return (getWidth() - 5.0f * BROWSE_PADDING) * PATCH_INFO_WIDTH_PERCENT;
}
