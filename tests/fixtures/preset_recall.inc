#ifdef OPXY_TEST_PRESET_RECALL
#include <ProjectCompanion.hpp>
extern "C" opxy::u32 sdk_control_kept_write(void*) __asm__("sdk_control_kept_write");
extern "C" void sdk_control_kept_load(const char*) __asm__("sdk_control_kept_load");
extern "C" {
const char* sdk_project_saving = nullptr;
void (*sdk_control_stopping)(const opxy::platform::ControlMachine&) = nullptr;
void (*sdk_control_starting)(const opxy::platform::ControlMachine&) = nullptr;
}
const opxy::platform::CompanionMachine probeCatalog[] = {{"probesynth", nullptr, nullptr, false}, {}};
const opxy::platform::CompanionMachine* sdk_companion_machines = probeCatalog;
opxy::u32 sdk_companion_reserved = 0;
namespace preset_test {
u8 scene;
u32 saves, loads, copied;

void writeProject(u8 expected) {
    auto* stream = openFile("demo.oxy", "wb");
    sdk_project_saving = "demo.xy";
    CHECK_PAIR(stream && sdk_control_kept_write(stream) == 1 && !closeFile(stream));
    sdk_project_saving = nullptr;
    auto& json = files.at("demo.oxy");
    const auto at = json.find("\"probesynth\": \"");
    CHECK_PAIR(at != std::string::npos);
    CHECK_PAIR(json.find(expected == 1 ? "\"AQ==\"" : "\"Ag==\"", at) != std::string::npos);
    json = R"({"format":"open-xy-project","version":1,"project":{"bytes":9,"crc32":"cbf43926"},"sections":{)" +
           json + "\"end\":{}}}";
}

void projectRecall() {
    start("probesynth", 5);
    auto& m = rows[2];
    m.save = [](u8* dst) -> u32 { ++saves; dst[0] = scene; return 1; };
    m.load = [](const u8* src, u32 n) {
        ++loads;
        copied = sdk_control_project_copied();
        scene = n ? src[0] : 0;
    };
    files["demo.xy"] = "123456789";
    scene = 1;
    host_heap::full = true;
    writeProject(1);
    auto& json = files.at("demo.oxy");
    const auto at = json.find("\"machines\"");
    CHECK_PAIR(at != std::string::npos);
    json.insert(at, "\"copies\":{\"probesynth\":\"1234abcd\"},");
    const auto readyFn = m.ready;
    m.ready = [] { return 0; };
    sdk_control_kept_load("demo.xy");
    CHECK_PAIR(!loads && opxy::detail::finishProjectRead);
    writeProject(1);
    m.ready = readyFn;
    CHECK_PAIR(json.find("1234abcd") != std::string::npos);
    // A save between readiness and the first GUI callback must keep the original bytes.
    scene = 2;
    writeProject(1);
    CHECK_PAIR(saves == 1 && !loads && json.find("1234abcd") != std::string::npos);
    opxy::detail::controllerDestination = project_word;
    ++generation;
    const auto before = opens;
    tickWith([](Service io) { CHECK_PAIR(scene == 1 && loads == 1 && io.capture(p)); });
    CHECK_PAIR(copied == 0x1234abcdu && !sdk_control_project_copied());
    host_heap::full = false;
    CHECK_PAIR(opens == before && !opxy::detail::finishProjectRead);
    scene = 2;
    writeProject(2);
    sdk_control_kept_load("demo.xy");
    CHECK_PAIR(scene == 2 && loads == 2 && !host_heap::blocks && !copied);
    m.ready = [] { return 0; };
    sdk_control_kept_load("demo.xy");
    m.ready = readyFn;
    generation += 2;
    tickWith([](Service io) { CHECK_PAIR(!scene && io.capture(p)); });
    m.ready = [] { return 0; };
    sdk_control_kept_load("demo.xy");
    m.ready = readyFn;
    sdk_control_kept_load("empty.xy");
    CHECK_PAIR(!opxy::detail::finishProjectRead && !host_heap::blocks && !scene);
}
} // namespace preset_test
#endif
