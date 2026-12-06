#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <functional>
#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

using Text = std::wstring;
using Bytes = std::vector<BYTE>;

enum class Restart { None, SignIn, Boot };
enum class Probe { Registry, Mouse, Keyboard, Hover, Mmcss, Power };
enum class State { Match, Partial, Different, Pending, SessionDiffers, Error, Unavailable };
enum class Binding { None, Ethernet, Nvidia };
enum class Offload { None, ReceiveSegment, PacketFilter };
enum class NativeTarget { None, VolumeLabel, OptionalFeature, ScheduledTask, PasswordAge };

struct Value {
    DWORD type;
    Bytes data;
    bool operator==(const Value&) const = default;
};

struct Target {
    HKEY root;
    Text path;
    Text name;
    std::optional<Value> expected;
    bool mustExist = false;
    bool enabled = true;
    bool supported = true;
    bool service = false;
    Offload offload = Offload::None;
    NativeTarget native = NativeTarget::None;
    Text instance;
};

struct Tweak {
    Text id;
    Text name;
    Text category;
    Restart restart;
    Text source;
    Text description;
    std::vector<Target> targets;
    Probe probe = Probe::Registry;
    Binding binding = Binding::None;
    Text deviceId;
    Text driverKey;
    Text deviceName;
    Text bindingIssue;
};

struct Report {
    State state;
    Text detail;
    bool complete() const { return state == State::Match || state == State::Pending || state == State::SessionDiffers; }
};

struct Outcome {
    Report report;
    Text message;
};

struct ValueEditor {
    Text name;
    Text address;
    Text current;
    Text pack;
    Text guide;
    Text suggested;
    Text input;
    Text limits;
    bool editable = false;
    bool removable = false;
};

struct Device {
    Text id;
    Text name;
    Text deviceClass;
    Text hardwareId;
    Text location;
};

struct Change {
    Text address;
    Text current;
    Text target;
    bool error = false;
};
struct Batch {
    Text label;
    std::vector<Text> rows;
    bool elevated = false;
    std::map<Text, Text> deviceIds;
    bool restored = false;
};

struct DriverDevice { Text id, key, name; };
const std::vector<Tweak>& catalog();
std::vector<Tweak> configuredCatalog();
std::vector<DriverDevice> driverDevices(Binding binding);
bool bindDriverDevice(Tweak& tweak, const Text& id);
Text selectedDriverDevice(Binding binding);
bool selectDriverDevice(Binding binding, const Text& id);
Text currentSession(Restart restart);
Text statusText(State state);
Text restartText(Restart restart);
Text windowsError(DWORD code);
Text appPath();
Text systemPath(const Text& file);
Text userSid();
bool isAdmin();
bool sameTarget(const Target& a, const Target& b);
bool hasConflict(const Tweak& a, const Tweak& b);
Text conflictDetails(const Tweak& a, const Tweak& b);
ValueEditor valueEditor(const Tweak& desired, size_t index);
bool setCustomValue(Tweak& desired, size_t index, const Text& input, bool remove);
bool requiresAdmin(const Tweak& tweak);
DWORD runWindowsPowerShell(const Text& script, DWORD timeout);
DWORD runElevated(const Text& file, const Text& args, const Text& directory = {});
Report inspect(const Tweak& tweak);
std::vector<Change> previewChanges(const Tweak& tweak);
Outcome apply(const Tweak& tweak);
using WorkProgress = std::function<bool(size_t, size_t, const Text&)>;
std::vector<Outcome> applyBatch(const std::vector<Tweak>& tweaks, Text& error, const WorkProgress& progress = {});
std::vector<Change> previewRestore(const Tweak& tweak);
std::optional<Batch> lastBatch();
std::vector<Batch> batchHistory();
Text batchDate(const Batch& batch);
std::vector<Change> previewBatchUndo(const Batch& batch);
std::vector<Outcome> undoBatch(const Text& expected, Text& error, bool historical = false);
bool hasRestorePoint(const Tweak& tweak, std::optional<size_t> field = {});
Outcome restore(const Tweak& tweak, std::optional<size_t> field = {});
std::vector<Device> devices(DWORD& error);
Text deviceSummary(const Device& device);
std::optional<uint64_t> storedIrqMask(const Device& device);
Text cpuTopology();
std::optional<uint64_t> parseProcessors(const Text& input, DWORD active);
Text processorList(uint64_t mask);
Tweak irqTweak(const Device& device, uint64_t mask);
bool selfTest();

std::optional<Tweak> currentTweak(const Text& id);

Text currentValues(const Tweak& tweak);
