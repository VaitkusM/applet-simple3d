// applet-simple3d — a minimal 3D viewer for triangle meshes and Bézier surfaces.
//
// A browser port of Peter Salvi's geo-framework
// (https://github.com/salvipeter/geo-framework) with the same features and key
// bindings, built on applet-framework.  Everything specific to this applet is
// in this one file: loading files, the menus and the sidebar, the keyboard
// shortcuts, and one script command (the recent files).  Rendering, curvature, picking and dragging come from
// the framework.
#include <af/af.hh>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

// File types offered by the Open dialog.
constexpr const char* kFileTypes = ".obj,.ply,.stl,.off,.bzr";

// Models shipped with the applet (the data/ directory).
constexpr const char* kSamples[] = {"blob.obj", "torus.obj", "bump.bzr", "saddle.bzr"};

constexpr const char* kHelp =
    "Mouse\n"
    "  drag: rotate   right-drag: pan   wheel or middle-drag: zoom\n"
    "  double-click a slider to type its value\n"
    "\n"
    "Keys\n"
    "  P  plain shading\n"
    "  M  mean curvature map\n"
    "  G  Gauss curvature map\n"
    "  L  slicing map (+ / - change the density, * slices along the view)\n"
    "  I  isophote lines\n"
    "  E  environment map\n"
    "  C  control net     S  solid     W  wireframe\n"
    "  O  orthographic projection\n"
    "  X / Y / Z  look along an axis     F  fit the view\n"
    "  R  reload the models, discarding edits\n"
    "\n"
    "Editing\n"
    "  A mesh vertex (while the wireframe is shown) or a control point (while "
    "the control net is shown) is selected by Shift-clicking it. Shift-drag one "
    "of the three arrows to move it along that axis; Ctrl-drag (Cmd-drag on "
    "macOS) moves it in the screen plane. Shift-click empty space to deselect. On touch screens, turn "
    "on \"Tap selects\" instead of holding Shift.\n"
    "\n"
    "Files\n"
    "  Meshes: OBJ, PLY, STL, OFF. Bezier surfaces: BZR (degrees n m, then "
    "(n+1)(m+1) control points). Files can also be dropped onto the viewer. "
    "File > Recent lists the files opened lately, also in earlier sessions; "
    "they are kept on this computer only.\n"
    "\n"
    "Scripting\n"
    "  Everything here can also be done by commands, from Python, Julia or "
    "JavaScript. In the browser, add ?python to the address of the page for a "
    "Python console in which app is this applet; app.help() says how a command "
    "is called and lists them, app.help(\"mesh.set\") describes one with its "
    "arguments and an example.";

}  // namespace

class Simple3D : public af::App {
public:
  Simple3D() : af::App({.title = "Simple 3D viewer"}) {}

private:
  // --- Models -------------------------------------------------------------------

  // The file each model was created from, so that Reload can restore it.
  // Script commands may add and remove scene objects at any time, so the
  // files are tied to the objects themselves, not to positions in the scene.
  struct Source {
    std::weak_ptr<af::Object> object;
    af::File file;
  };
  std::vector<Source> sources_;

  // The files named at start-up that have not arrived yet (they are fetched
  // asynchronously in the browser), by the names they arrive under.
  std::vector<std::string> startupFiles_;

  // The name a file at `location` (a path or URL) is delivered under: what
  // follows the last slash, without query or fragment (af::File::name).
  static std::string nameOf(std::string_view location) {
    location = location.substr(0, location.find_first_of("?#"));
    const auto slash = location.find_last_of("/\\");
    return std::string(slash == std::string_view::npos ? location : location.substr(slash + 1));
  }

  // Create the scene object for a file.  Throws af::Error if it cannot be read.
  static std::shared_ptr<af::Object> makeObject(const af::File& file) {
    const std::string format = af::formatOf(file.name);
    if (format == "bzr")
      return std::make_shared<af::SurfaceObject>(file.name, af::readBZR(file.data));
    if (!af::isMeshFormat(format)) throw af::Error("unsupported file type");
    auto mesh = std::make_shared<af::MeshObject>(file.name, af::readMesh(file.data, format));
    mesh->editableVertices = true;  // vertices can be dragged while the wireframe is shown
    return mesh;
  }

  // The files opened lately, also in earlier sessions: File > Recent.
  af::RecentFiles recent_;

  // Add a model to the scene; with `replace`, remove everything else first.
  // Throws af::Error, changing nothing, if the file cannot be read.
  // `sample`: it is the bundled sample of that name; `remember`: it goes to
  // the top of the recent files.
  void load(af::File file, bool replace, bool sample = false, bool remember = true) {
    std::shared_ptr<af::Object> object;
    try {
      object = makeObject(file);
    } catch (const std::exception& e) {
      throw af::Error("Could not open " + file.name + ": " + e.what());
    }
    if (replace) scene.clear();
    status("Loaded " + file.name);
    if (remember) recent_.add(file, sample);
    scene.objects.push_back(object);
    // Forget the files of objects that are gone, remember this one.
    std::erase_if(sources_, [](const Source& s) { return s.object.expired(); });
    sources_.push_back({object, std::move(file)});
    resetView();
  }

  // load() for the interface: a failure is shown instead of thrown.
  void open(af::File file, bool replace, bool sample = false, bool remember = true) {
    try {
      load(std::move(file), replace, sample, remember);
    } catch (const af::Error& e) {
      status(e.what());
    }
  }

  void loadSample(const std::string& name, bool replace, bool remember = true) {
    if (auto file = af::platform::readData(AF_DATA_DIR, name)) open(std::move(*file), replace, true, remember);
    else status("Missing sample " + name);
  }

  // One of the recent files, again: it replaces the scene, like File > Open.
  void openRecent(const af::RecentFiles::Entry& entry) {
    if (entry.sample) loadSample(entry.name, true);
    else open(af::File{entry.name, entry.data}, true);
  }

  // Restore every model from its file, discarding edits.  The view is kept.
  void reload() {
    for (auto& slot : scene.objects) {
      const auto source = std::find_if(sources_.begin(), sources_.end(),
                                       [&](const Source& s) { return s.object.lock() == slot; });
      if (source == sources_.end()) continue;  // not loaded from a file (added by a script)
      const bool visible = slot->visible;
      slot = makeObject(source->file);  // parsed fine before, so it will again
      slot->visible = visible;
      source->object = slot;
    }
    editor.clear();
  }

  // Frame the scene and adapt the slicing density to its size: 20 stripe
  // pairs across the largest extent.
  void resetView() {
    const af::Box3 box = scene.bounds();
    if (box.empty()) return;
    fitView();
    style.slicingScale = 20.0 / std::max(box.size().maxCoeff(), 1e-12);
    editor.clear();
  }

  // --- View ---------------------------------------------------------------------

  void showField(const char* field) {
    style.shading = af::Shading::Field;
    style.field = field;
  }

  void lookAlong(const af::Vec3& direction, const af::Vec3& up) {
    view.camera.lookAlong(direction, up);
    fitView();
  }

  void openDialog(bool replace) {
    af::platform::openFile(kFileTypes, [this, replace](af::File file) { open(std::move(file), replace); });
  }

  // --- Hooks ----------------------------------------------------------------------

  void setup() override {
    // Files named in the URL (?file=...) or on the command line arrive through
    // onFile(); without any, start with a sample.
    for (const std::string& location : af::platform::startupFiles()) startupFiles_.push_back(nameOf(location));
    recent_.restore();
    // (The sample everybody starts with is not news for the recent files.)
    if (startupFiles_.empty()) loadSample(kSamples[0], true, false);

    af::commands().add(
        "recent",
        R"(Get the recent files (File > Recent; twenty at most). Optionally open one, take one off the list, or empty the list.
Arguments:
  open: integer, optional - open that file of the list again, counted from 0, replacing the scene
  remove: integer, optional - take that file off the list, counted from 0
  clear: true or false, optional - empty the list
Returns:
  files: a list, most recent first, with for each file its name, sample (true for a bundled sample) and bytes (its size)
Example: {"open": 0})",
        [this](const af::Json& args, const af::Arrays&) {
          if (args.contains("open")) {
            const std::int64_t index = args["open"].get<std::int64_t>();
            if (index < 0 || std::size_t(index) >= recent_.entries().size())
              throw af::Error("there is no such recent file");
            const af::RecentFiles::Entry entry = recent_.entries()[std::size_t(index)];  // (opening reorders the list)
            if (entry.sample) {
              auto file = af::platform::readData(AF_DATA_DIR, entry.name);
              if (!file) throw af::Error("Missing sample " + entry.name);
              load(std::move(*file), true, true);
            } else {
              load(af::File{entry.name, entry.data}, true);
            }
          } else if (args.contains("remove")) {
            const std::int64_t index = args["remove"].get<std::int64_t>();
            if (index < 0 || std::size_t(index) >= recent_.entries().size())
              throw af::Error("there is no such recent file");
            recent_.remove(std::size_t(index));
          } else if (args.value("clear", false)) {
            recent_.clear();
          }
          af::Reply reply;
          reply.result["files"] = af::Json::array();
          for (const af::RecentFiles::Entry& entry : recent_.entries())
            reply.result["files"].push_back(
                {{"name", entry.name}, {"sample", entry.sample}, {"bytes", entry.data.size()}});
          requestRedraw();
          return reply;
        });
  }

  // A dropped file replaces the scene, like File > Open.  Several files given
  // at start-up are shown together.  Throws if the file cannot be read; the
  // framework shows the message (or returns it to a script).
  void onFile(af::File file) override {
    // One of those is recognized by its name — not by counting arrivals: a
    // start-up file that fails to load never arrives.
    const auto expected = std::find(startupFiles_.begin(), startupFiles_.end(), file.name);
    const bool startingUp = expected != startupFiles_.end();
    if (startingUp) startupFiles_.erase(expected);
    load(std::move(file), !startingUp);
  }

  void onKey(ImGuiKey key) override {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.KeyCtrl || io.KeySuper) {
      if (key == ImGuiKey_O || key == ImGuiKey_I) {
        if (af::platform::hasFileDialog()) openDialog(key == ImGuiKey_O);
        else status("No file dialog here: drop a file onto the window");
      }
      return;
    }
    if (io.KeyAlt) return;
    switch (key) {
      case ImGuiKey_P: style.shading = af::Shading::Plain; break;
      case ImGuiKey_M: showField("mean"); break;
      case ImGuiKey_G: showField("gauss"); break;
      case ImGuiKey_L: style.shading = af::Shading::Slicing; break;
      case ImGuiKey_I: style.shading = af::Shading::Isophotes; break;
      case ImGuiKey_E: style.shading = af::Shading::Environment; break;
      case ImGuiKey_C: style.handles = !style.handles; break;
      case ImGuiKey_S: style.solid = !style.solid; break;
      case ImGuiKey_W: style.wireframe = !style.wireframe; break;
      case ImGuiKey_O: view.camera.orthographic = !view.camera.orthographic; break;
      case ImGuiKey_X: lookAlong({1, 0, 0}, {0, 1, 0}); break;
      case ImGuiKey_Y: lookAlong({0, 1, 0}, {0, 0, 1}); break;
      case ImGuiKey_Z: lookAlong({0, 0, 1}, {1, 0, 0}); break;
      case ImGuiKey_F: fitView(); break;
      case ImGuiKey_R: reload(); break;
      // The numeric keypad as in the original, plus the main-row keys for
      // keyboards without one.
      case ImGuiKey_KeypadAdd:
      case ImGuiKey_Equal: style.slicingScale *= 2; break;
      case ImGuiKey_KeypadSubtract:
      case ImGuiKey_Minus: style.slicingScale /= 2; break;
      case ImGuiKey_KeypadMultiply:
      case ImGuiKey_8: style.slicingDirection = view.camera.forward(); break;
      default: break;
    }
  }

  void gui() override {
    menuBar();
    if (showHelp_) {
      ImGui::SetNextWindowSize({520, 0}, ImGuiCond_FirstUseEver);
      if (ImGui::Begin("Help", &showHelp_)) ImGui::TextWrapped("%s", kHelp);
      ImGui::End();
    }
    if (!beginSidebar("Display")) return;
    shadingSection();
    objectsSection();
    editingSection();
    if (ImGui::CollapsingHeader("Appearance")) {
      af::panels::appearance(style);
      af::panels::color("Background", config.background);
    }
    endSidebar();
  }

  // --- Interface ----------------------------------------------------------------------

  bool showHelp_ = false;

  void menuBar() {
    if (!ImGui::BeginMainMenuBar()) return;
    if (ImGui::BeginMenu("File")) {
      // The desktop build has no file dialog: files are dropped onto the window.
      const bool dialog = af::platform::hasFileDialog();
      if (ImGui::MenuItem("Open...", "Ctrl+O", false, dialog)) openDialog(true);
      if (ImGui::MenuItem("Import...", "Ctrl+I", false, dialog)) openDialog(false);
      if (!dialog) ImGui::TextDisabled("(drop files onto the window)");
      if (ImGui::BeginMenu("Samples")) {
        for (const char* sample : kSamples)
          if (ImGui::MenuItem(sample)) loadSample(sample, true);
        ImGui::EndMenu();
      }
      // The files opened lately, here and in earlier sessions (af/recent.hh).
      if (ImGui::BeginMenu("Recent", !recent_.entries().empty())) {
        std::optional<af::RecentFiles::Entry> chosen;  // opened after the loop: opening reorders the list
        std::optional<std::size_t> removed;            // likewise
        for (std::size_t i = 0; i < recent_.entries().size(); ++i) {
          const af::RecentFiles::Entry& entry = recent_.entries()[i];
          ImGui::PushID(int(i));
          // (A button does not close the menu: several can be removed in a row.)
          if (ImGui::SmallButton("x")) removed = i;
          ImGui::SetItemTooltip("Remove from this list");
          ImGui::SameLine();
          if (ImGui::MenuItem(entry.name.c_str(), entry.sample ? "sample" : nullptr)) chosen = entry;
          ImGui::PopID();
        }
        if (removed) recent_.remove(*removed);
        ImGui::Separator();
        if (ImGui::MenuItem("Clear this list")) recent_.clear();
        ImGui::SetItemTooltip("The list, with the files in it, is kept on this computer between sessions:\n"
                              "in the browser's storage for this page, or in a configuration folder on the desktop.");
        ImGui::EndMenu();
        if (chosen) openRecent(*chosen);
      }
      ImGui::Separator();
      if (ImGui::MenuItem("Reload", "R")) reload();
      // The picture is taken when this frame is complete.
      if (ImGui::MenuItem("Save picture"))
        capture([](std::string png) { af::platform::saveFile("simple3d.png", png); });
      ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
      if (ImGui::MenuItem("Fit", "F")) fitView();
      if (ImGui::MenuItem("Along X", "X")) lookAlong({1, 0, 0}, {0, 1, 0});
      if (ImGui::MenuItem("Along Y", "Y")) lookAlong({0, 1, 0}, {0, 0, 1});
      if (ImGui::MenuItem("Along Z", "Z")) lookAlong({0, 0, 1}, {1, 0, 0});
      ImGui::Separator();
      ImGui::MenuItem("Orthographic", "O", &view.camera.orthographic);
      ImGui::EndMenu();
    }
    if (ImGui::MenuItem("Help")) showHelp_ = !showHelp_;
    ImGui::EndMainMenuBar();
  }

  void shadingSection() {
    // One radio button per map, labelled with its key.
    const auto map = [&](const char* label, af::Shading shading, const char* field = nullptr) {
      const bool active = style.shading == shading && (!field || style.field == field);
      if (ImGui::RadioButton(label, active)) {
        style.shading = shading;
        if (field) style.field = field;
      }
    };
    map("Plain (P)", af::Shading::Plain);
    map("Mean curvature (M)", af::Shading::Field, "mean");
    map("Gauss curvature (G)", af::Shading::Field, "gauss");
    map("Slicing (L)", af::Shading::Slicing);
    map("Isophotes (I)", af::Shading::Isophotes);
    map("Environment (E)", af::Shading::Environment);

    ImGui::Spacing();
    ImGui::Checkbox("Solid (S)", &style.solid);
    ImGui::SameLine();
    ImGui::Checkbox("Wireframe (W)", &style.wireframe);
    ImGui::Checkbox("Control net (C)", &style.handles);

    if (style.shading == af::Shading::Field) {
      ImGui::SeparatorText("Curvature range");
      // Show the range in use; editing it switches to a manual range.
      const af::Range current = scene.fieldRange(style);
      double range[2] = {current.min, current.max};
      if (ImGui::InputScalarN("Min / max", ImGuiDataType_Double, range, 2, nullptr, nullptr, "%.5g")) {
        style.range = {std::min(range[0], 0.0), std::max(range[1], 0.0)};
        style.rangeMode = af::RangeMode::Manual;
      }
      bool automatic = style.rangeMode != af::RangeMode::Manual;
      if (ImGui::Checkbox("Automatic", &automatic)) {
        style.range = current;  // a manual range starts from the automatic one
        style.rangeMode = automatic ? af::RangeMode::Robust : af::RangeMode::Manual;
      }
      if (style.rangeMode == af::RangeMode::Robust) {
        static constexpr double kMin = 0.001, kMax = 0.5;
        ImGui::SliderScalar("Cutoff ratio", ImGuiDataType_Double, &style.cutoff, &kMin, &kMax, "%.3f",
                            ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("Fraction of the most extreme values ignored at each end");
      }
    } else if (style.shading == af::Shading::Slicing) {
      ImGui::SeparatorText("Slicing");
      af::Vec3& d = style.slicingDirection;
      double direction[3] = {d.x(), d.y(), d.z()};
      if (ImGui::InputScalarN("Direction", ImGuiDataType_Double, direction, 3, nullptr, nullptr, "%.3f")) {
        const af::Vec3 v(direction[0], direction[1], direction[2]);
        if (v.norm() > 0) d = v.normalized();  // a zero vector has no direction
      }
      if (ImGui::Button("Use view direction (*)")) d = view.camera.forward();
      static constexpr double kMin = 0.0;
      ImGui::DragScalar("Density", ImGuiDataType_Double, &style.slicingScale,
                        float(std::max(0.01 * style.slicingScale, 1e-9)), &kMin, nullptr, "%.6g");
      ImGui::SetItemTooltip("Stripe pairs per unit length; + and - double and halve it");
    }
  }

  void objectsSection() {
    ImGui::SeparatorText("Models");
    for (std::size_t i = 0; i < scene.objects.size(); ++i) {
      af::Object& object = *scene.objects[i];
      ImGui::PushID(int(i));
      ImGui::Checkbox(object.name.c_str(), &object.visible);
      ImGui::SameLine(ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight());
      if (ImGui::SmallButton("x")) {
        scene.objects.erase(scene.objects.begin() + std::ptrdiff_t(i));
        ImGui::PopID();
        break;  // the list changed; continue next frame
      }
      ImGui::SetItemTooltip("Remove");
      ImGui::PopID();
    }
    if (scene.objects.empty()) ImGui::TextDisabled("Nothing loaded. Use File > Open or drop a file.");
  }

  void editingSection() {
    ImGui::SeparatorText("Editing");
    ImGui::Checkbox("Tap selects", &editor.clickSelects);
    ImGui::SetItemTooltip("Select and drag with a plain click or tap, without holding Shift");
    const auto object = editor.selectedObject();
    if (auto position = editor.selectedPosition(style); object && position) {
      ImGui::Text("%s, point %zu", object->name.c_str(), editor.selectedHandle());
      if (ImGui::InputScalarN("Position", ImGuiDataType_Double, position->data(), 3, nullptr, nullptr, "%.5g"))
        object->moveHandle(editor.selectedHandle(), *position);
    } else {
      ImGui::TextDisabled("Shift-click a vertex or control point.");
    }
  }
};

AF_MAIN(Simple3D)
