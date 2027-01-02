// The console's line parser (ADR 0007 rule 6, issue #19).
#include <doctest/doctest.h>

#include "spyglass/console/parse.h"

using namespace spyglass::console;

namespace {

template <class T>
bool is(const Parsed& p) {
    return std::holds_alternative<Command>(p) && std::holds_alternative<T>(std::get<Command>(p));
}

std::string usage(const Parsed& p) {
    return std::holds_alternative<Usage>(p) ? std::get<Usage>(p).message : "";
}

}  // namespace

TEST_CASE("acquire parses") { CHECK(is<Acquire>(parse("acquire"))); }
TEST_CASE("release parses") { CHECK(is<Release>(parse("release"))); }
TEST_CASE("none parses") { CHECK(is<ClearTarget>(parse("none"))); }

TEST_CASE("reset parses") { CHECK(is<Reset>(parse("reset"))); }
TEST_CASE("status parses") { CHECK(is<Status>(parse("status"))); }
TEST_CASE("quit parses") { CHECK(is<Quit>(parse("quit"))); }
TEST_CASE("help parses") { CHECK(is<Help>(parse("help"))); }

TEST_CASE("a command is matched whatever its case and surrounding space") {
    CHECK(is<Acquire>(parse("  ACQUIRE \r")));
}

TEST_CASE("track parses its callsign") {
    CHECK(std::get<Track>(std::get<Command>(parse("track EZY41PR"))).callsign.value() == "EZY41PR");
}

TEST_CASE("track joins a callsign typed with spaces") {
    CHECK(std::get<Track>(std::get<Command>(parse("track ezy 41-pr"))).callsign.value() == "EZY41PR");
}

TEST_CASE("track without a callsign is a usage error") {
    CHECK(usage(parse("track")) == "usage: track <callsign>");
}

TEST_CASE("track with no letters or digits is a usage error") {
    CHECK(usage(parse("track --")) == "usage: track <callsign>");
}

TEST_CASE("position parses latitude") {
    CHECK(std::get<Position>(std::get<Command>(parse("position 53.361379 -2.271891 132.6"))).latDeg ==
          doctest::Approx(53.361379));
}

TEST_CASE("position parses longitude") {
    CHECK(std::get<Position>(std::get<Command>(parse("position 53.361379 -2.271891 132.6"))).lonDeg ==
          doctest::Approx(-2.271891));
}

TEST_CASE("position parses altitude") {
    CHECK(*std::get<Position>(std::get<Command>(parse("position 53.361379 -2.271891 132.6"))).altM ==
          doctest::Approx(132.6));
}

TEST_CASE("position may leave out the altitude") {
    CHECK_FALSE(std::get<Position>(std::get<Command>(parse("position 53.36 -2.27"))).altM.has_value());
}

TEST_CASE("position with one number is a usage error") {
    CHECK(usage(parse("position 53.36")) == "usage: position <lat> <lon> [alt m MSL]");
}

TEST_CASE("position with a word for a number is a usage error") {
    CHECK(usage(parse("position 53.36 west")) == "usage: position <lat> <lon> [alt m MSL]");
}

TEST_CASE("position with trailing junk is a usage error") {
    CHECK(usage(parse("position 53.36 -2.27 132 5")) == "usage: position <lat> <lon> [alt m MSL]");
}

TEST_CASE("position with a number followed by letters is a usage error") {
    CHECK(usage(parse("position 53.36x -2.27")) == "usage: position <lat> <lon> [alt m MSL]");
}

TEST_CASE("position out of range is a usage error") {
    CHECK(usage(parse("position 91 -2.27")) == "latitude must be within ±90 and longitude within ±180");
}

TEST_CASE("position with a longitude past 180 is a usage error") {
    CHECK(usage(parse("position 53 181")) == "latitude must be within ±90 and longitude within ±180");
}

TEST_CASE("position with an altitude that isn't finite is a usage error") {
    CHECK(usage(parse("position 53 -2 inf")) == "usage: position <lat> <lon> [alt m MSL]");
}

TEST_CASE("an unknown command names help") {
    CHECK(usage(parse("take")) == "unknown command 'take': type help");
}

TEST_CASE("a command with arguments it doesn't take is a usage error") {
    CHECK(usage(parse("release now")) == "usage: release");
}

TEST_CASE("an empty line is nothing to do") { CHECK(std::holds_alternative<Empty>(parse("   "))); }

TEST_CASE("help lists every command") {
    CHECK(
        helpText() ==
        "acquire                             take the sim's camera where it is\n"
        "acquire [ICAO] <view>               take the camera at a saved view\n"
        "release                             give the camera back\n"
        "position <lat> <lon> [alt]          move the camera (alt in m MSL; left out, keeps the current "
        "one)\n"
        "position save [ICAO] <view>         save the camera's view under that name\n"
        "position load [ICAO] <view>         move the camera to a saved view\n"
        "position list [ICAO]                list an airport's saved views\n"
        "position default [ICAO] <view>      make a saved view the airport's default\n"
        "position rename [ICAO] <old> <new>  give a saved view another name\n"
        "position delete [ICAO] <view>       remove a saved view\n"
        "track <callsign>                    aim at that aircraft\n"
        "none                                stop aiming at an aircraft\n"
        "range <NM>                          stop aiming at an aircraft that flies off beyond this: 1 to 20, "
        "5 "
        "to start with\n"
        "autozoom off|wide|spotter           zoom with the target's distance (wide: far out, spotter: close "
        "up), or stop\n"
        "cinematic on|off                    swing the camera to a new aircraft, or jump straight to it\n"
        "cinematic <deg/s>                   swing no faster than this: 10 to 120, 30 to start with\n"
        "voice on|off                        aim at whichever aircraft is transmitting, from TrackAudio\n"
        "voice <seconds>                     stay at least this long on each: 1 to 60, 4 to start with\n"
        "labels off|on|active|all            label the aircraft, or also those near the camera (active: not "
        "parked)\n"
        "labels auto|day|night               dark labels at night in the sim, or always light or dark\n"
        "labels card|radar                   label with airline and route, or as a controller's radar label\n"
        "ui on|off                           open Spyglass's window, now and at each start, or close it\n"
        "phone [on|off|forget]               open Spyglass on a phone or tablet at home, with the code it "
        "shows\n"
        "reset                               centre the aircraft again after the look keys\n"
        "status                              show the camera, target and X-Plane link\n"
        "position undo                       bring back the view removed last\n"
        "position import <zip>               add the views in a file someone shared\n"
        "position export [ICAO]              put an airport's saved views in a zip file to share\n"
        "position export all                 put every saved view in one\n"
        "quit                                release the camera and exit\n"
        "Without an ICAO, the airport is the last one named, or the one whose views are nearby.\n"
        "pos is short for position.\n"
        "To import a zip file of views, you can also drop it on this window and press Enter.");
}

TEST_CASE("EuroScope's help is the console's with radar and click in place of what needs its window") {
    std::string console = helpText();
    const auto first = console.find("position undo");
    console.erase(first, console.find("Without an ICAO") - first);
    console.erase(console.find("\nTo import"));
    const std::string radar =
        "radar on|off                        draw the camera and saved views on the radar screen, or hide "
        "them\n"
        "click ctrl|alt|shift                the key to hold when you click an aircraft to follow it\n";
    console.insert(console.find("Without an ICAO"), radar);
    CHECK(helpText(Front::EuroScope) == console);
}

TEST_CASE("phone parses what it is asked for") {
    const auto ask = [](const char* line) { return std::get<Phone>(std::get<Command>(parse(line))).ask; };
    CHECK(ask("phone") == Phone::Ask::Code);
    CHECK(ask("PHONE On") == Phone::Ask::On);
    CHECK(ask("phone off") == Phone::Ask::Off);
    CHECK(ask("phone forget") == Phone::Ask::Forget);
    CHECK(usage(parse("phone home")) == "usage: phone [on|off|forget]");
    CHECK(usage(parse("phone on now")) == "usage: phone [on|off|forget]");
}

TEST_CASE("radar parses its setting in any case") {
    CHECK(std::get<Radar>(std::get<Command>(parse("radar ON"))).on);
    CHECK_FALSE(std::get<Radar>(std::get<Command>(parse("radar off"))).on);
}

TEST_CASE("radar without on or off shows its usage") {
    for (const char* bad : {"radar", "radar maybe", "radar off now"}) {
        CAPTURE(bad);
        CHECK(usage(parse(bad)) == "usage: radar on|off");
    }
}

TEST_CASE("click parses its key in any case") {
    CHECK(std::get<SetClickKey>(std::get<Command>(parse("click CTRL"))).key == ClickKey::Ctrl);
    CHECK(std::get<SetClickKey>(std::get<Command>(parse("click alt"))).key == ClickKey::Alt);
    CHECK(std::get<SetClickKey>(std::get<Command>(parse("click Shift"))).key == ClickKey::Shift);
}

TEST_CASE("click without a key it knows shows its usage") {
    for (const char* bad : {"click", "click space", "click alt now"}) {
        CAPTURE(bad);
        CHECK(usage(parse(bad)) == "usage: click ctrl|alt|shift");
    }
}

TEST_CASE("only a whole plain number is a coordinate") {
    for (const char* bad : {"0x10", "+5", "1e", "1.5x", "1,5", "--1", "nan", "inf", "1e999", "."}) {
        CAPTURE(bad);
        CHECK(std::holds_alternative<Usage>(parse(std::string("position ") + bad + " 0")));
    }
    for (const char* good : {"51.4718", "-0.5", "5", ".5", "1e1"}) {
        CAPTURE(good);
        CHECK(std::holds_alternative<Command>(parse(std::string("position ") + good + " 0")));
    }
}

TEST_CASE("autozoom on, its name up to 0.2.1, parses as wide") {
    const auto p = parse("autozoom on");
    CHECK((is<AutoZoom>(p) && std::get<AutoZoom>(std::get<Command>(p)).mode == AutoZoomMode::Wide));
}

TEST_CASE("autozoom wide parses as wide") {
    const auto p = parse("autozoom wide");
    CHECK((is<AutoZoom>(p) && std::get<AutoZoom>(std::get<Command>(p)).mode == AutoZoomMode::Wide));
}

TEST_CASE("autozoom spotter parses as spotter") {
    const auto p = parse("autozoom Spotter");
    CHECK((is<AutoZoom>(p) && std::get<AutoZoom>(std::get<Command>(p)).mode == AutoZoomMode::Spotter));
}

TEST_CASE("autozoom off parses as off") {
    const auto p = parse("AutoZoom OFF");
    CHECK((is<AutoZoom>(p) && std::get<AutoZoom>(std::get<Command>(p)).mode == AutoZoomMode::Off));
}

TEST_CASE("cinematic parses as on or off") {
    const auto on = parse("cinematic on");
    CHECK((is<Cinematic>(on) && std::get<Cinematic>(std::get<Command>(on)).on));
    const auto off = parse("Cinematic OFF");
    CHECK((is<Cinematic>(off) && !std::get<Cinematic>(std::get<Command>(off)).on));
}

TEST_CASE("cinematic with anything else shows its usage") {
    const std::string expected = "usage: cinematic on|off, or cinematic <deg/s>";
    CHECK(usage(parse("cinematic")) == expected);
    CHECK(usage(parse("cinematic slow")) == expected);
    CHECK(usage(parse("cinematic off now")) == expected);
    CHECK(usage(parse("cinematic 60 fast")) == expected);
}

TEST_CASE("cinematic with a speed turns it on at that speed") {
    const auto parsed = parse("cinematic 60");
    REQUIRE(is<Cinematic>(parsed));
    const auto wanted = std::get<Cinematic>(std::get<Command>(parsed));
    CHECK(wanted.on);
    CHECK(wanted.panDegPerSecond == 60);
}

TEST_CASE("cinematic takes speeds from 10 to 120") {
    CHECK(is<Cinematic>(parse("cinematic 10")));
    CHECK(is<Cinematic>(parse("cinematic 120")));
    const std::string expected = "cinematic's speed must be from 10 to 120 degrees a second";
    CHECK(usage(parse("cinematic 9.9")) == expected);
    CHECK(usage(parse("cinematic 121")) == expected);
    CHECK(usage(parse("cinematic -30")) == expected);
}

TEST_CASE("voice parses as on or off, and shows its usage for anything else") {
    const auto on = parse("voice on");
    CHECK((is<Voice>(on) && std::get<Voice>(std::get<Command>(on)).on));
    const auto off = parse("Voice OFF");
    CHECK((is<Voice>(off) && !std::get<Voice>(std::get<Command>(off)).on));
    CHECK(usage(parse("voice")) == "usage: voice on|off, or voice <seconds>");
    CHECK(usage(parse("voice on 118.5")) == "usage: voice on|off, or voice <seconds>");
}

TEST_CASE("voice parses as a time from 1 to 60 seconds, which turns it on") {
    const auto parsed = parse("voice 7.5");
    REQUIRE(is<Voice>(parsed));
    CHECK(std::get<Voice>(std::get<Command>(parsed)).on);
    CHECK(std::get<Voice>(std::get<Command>(parsed)).staySeconds == 7.5);
    CHECK(is<Voice>(parse("voice 1")));
    CHECK(is<Voice>(parse("voice 60")));
    const std::string expected = "voice's time on each aircraft must be from 1 to 60 seconds";
    CHECK(usage(parse("voice 0")) == expected);
    CHECK(usage(parse("voice 61")) == expected);
}

TEST_CASE("range parses as a distance from 1 to 20 NM") {
    const auto parsed = parse("Range 7.5");
    REQUIRE(is<SetRange>(parsed));
    CHECK(std::get<SetRange>(std::get<Command>(parsed)).range.nm() == 7.5);
    CHECK(is<SetRange>(parse("range 1")));
    CHECK(is<SetRange>(parse("range 20")));
    const std::string expected = "the range must be from 1 to 20 NM";
    CHECK(usage(parse("range 0.5")) == expected);
    CHECK(usage(parse("range 21")) == expected);
    CHECK(usage(parse("range -5")) == expected);
}

TEST_CASE("range with anything else shows its usage") {
    CHECK(usage(parse("range")) == "usage: range <NM>");
    CHECK(usage(parse("range far")) == "usage: range <NM>");
    CHECK(usage(parse("range 10 NM")) == "usage: range <NM>");
}

TEST_CASE("ui parses as on or off") {
    CHECK(std::get<Ui>(std::get<Command>(parse("ui on"))).on);
    CHECK_FALSE(std::get<Ui>(std::get<Command>(parse("UI Off"))).on);
    CHECK(usage(parse("ui")) == "usage: ui on|off");
    CHECK(usage(parse("ui on now")) == "usage: ui on|off");
}

TEST_CASE("autozoom without a mode shows its usage") {
    CHECK(usage(parse("autozoom")) == "usage: autozoom off|wide|spotter");
}

TEST_CASE("autozoom with another word shows its usage") {
    CHECK(usage(parse("autozoom yes")) == "usage: autozoom off|wide|spotter");
}

TEST_CASE("autozoom with extra words shows its usage") {
    CHECK(usage(parse("autozoom on now")) == "usage: autozoom off|wide|spotter");
}

namespace {

template <class T>
T command(std::string_view line) {
    return std::get<T>(std::get<Command>(parse(line)));
}

}  // namespace

TEST_CASE("acquire takes a view at the airport in context") {
    CHECK(command<Acquire>("acquire Tower").view->name.value() == "tower");
}

TEST_CASE("acquire with one word leaves the airport to context") {
    CHECK_FALSE(command<Acquire>("acquire tower").view->icao.has_value());
}

TEST_CASE("acquire takes an ICAO before the view") {
    CHECK(command<Acquire>("acquire egcc tower").view->icao->value() == "EGCC");
}

TEST_CASE("acquire alone takes the camera where it is") { CHECK_FALSE(command<Acquire>("acquire").view); }

TEST_CASE("acquire with a first word that isn't an ICAO shows its usage") {
    CHECK(usage(parse("acquire egc tower")) == "usage: acquire [ICAO] [view]");
}

TEST_CASE("acquire with three words shows its usage") {
    CHECK(usage(parse("acquire egcc south tower")) == "usage: acquire [ICAO] [view]");
}

TEST_CASE("acquire with a view name it can't take shows what a name is") {
    CHECK(usage(parse("acquire tower.1")) == "a view's name is up to 32 letters, digits, - and _");
}

TEST_CASE("position save takes the view's name") {
    CHECK(command<SaveView>("position save tower").ref.name.value() == "tower");
}

TEST_CASE("position save takes an ICAO") {
    CHECK(command<SaveView>("Position SAVE eddf apron").ref.icao->value() == "EDDF");
}

TEST_CASE("position save with one word leaves the airport to context") {
    CHECK_FALSE(command<SaveView>("position save egcc").ref.icao.has_value());
}

TEST_CASE("position save without a name shows its usage") {
    CHECK(usage(parse("position save")) == "usage: position save [ICAO] <view>");
}

TEST_CASE("position save with a first word that isn't an ICAO shows its usage") {
    CHECK(usage(parse("position save tower two")) == "usage: position save [ICAO] <view>");
}

TEST_CASE("position save with three words shows its usage") {
    CHECK(usage(parse("position save egcc tower two")) == "usage: position save [ICAO] <view>");
}

TEST_CASE("position load takes the view") {
    CHECK(command<LoadView>("position load egcc tower").ref.name.value() == "tower");
}

TEST_CASE("position default takes the view") {
    CHECK(command<DefaultView>("position default tower").ref.name.value() == "tower");
}

TEST_CASE("position rename takes the view and its new name") {
    const auto named = command<RenameView>("position rename egcc Tower Cab");
    CHECK(named.ref.icao->value() == "EGCC");
    CHECK(named.ref.name.value() == "tower");
    CHECK(named.newName.value() == "cab");
}

TEST_CASE("pos rename without an ICAO leaves the airport to the context") {
    const auto named = command<RenameView>("pos rename tower cab");
    CHECK_FALSE(named.ref.icao.has_value());
    CHECK(named.ref.name.value() == "tower");
    CHECK(named.newName.value() == "cab");
}

TEST_CASE("position rename without both names, or with too many words, shows its usage") {
    for (const char* line : {"position rename", "position rename tower", "position rename tower cab two",
                             "position rename egcc tower cab two"}) {
        CAPTURE(line);
        CHECK(usage(parse(line)) == "usage: position rename [ICAO] <old> <new>");
    }
}

TEST_CASE("position rename to a name that can't be one says what can") {
    CHECK(usage(parse("position rename tower tower.1")) ==
          "a view's name is up to 32 letters, digits, - and _");
}

TEST_CASE("position delete takes the view") {
    CHECK(command<DeleteView>("position delete egcc tower").ref.icao->value() == "EGCC");
    command<UndeleteView>("position undo");
    CHECK(usage(parse("position undo tower")) == "usage: position undo");
}

TEST_CASE("position delete without a name shows its usage") {
    CHECK(usage(parse("position delete")) == "usage: position delete [ICAO] <view>");
}

TEST_CASE("position list alone lists the airport in context") {
    CHECK_FALSE(command<ListViews>("position list").icao.has_value());
}

TEST_CASE("position list takes an ICAO") {
    CHECK(command<ListViews>("position list egcc").icao->value() == "EGCC");
}

TEST_CASE("position list with a word that isn't an ICAO shows its usage") {
    CHECK(usage(parse("position list tower")) == "usage: position list [ICAO]");
}

TEST_CASE("position with a word that names no action shows both usages") {
    CHECK(usage(parse("position go tower")) ==
          "usage: position <lat> <lon> [alt m MSL], or position "
          "save|load|list|default|rename|delete|undo|import|export");
}

TEST_CASE("pos is short for position with a view") {
    CHECK(command<LoadView>("POS load egss tower").ref.name.value() == "tower");
}

TEST_CASE("pos is short for position with coordinates") {
    CHECK(command<Position>("pos 51.88 0.23").latDeg == doctest::Approx(51.88));
}

TEST_CASE("position set names its new name, load") {
    CHECK(usage(parse("position set tower")) == "position set is now position load [ICAO] <view>");
}

TEST_CASE("the old name, label, still works") {
    CHECK(std::get<Label>(std::get<Command>(parse("label on"))).mode == LabelMode::On);
}
TEST_CASE("labels on parses as on") {
    CHECK(std::get<Label>(std::get<Command>(parse("labels On"))).mode == LabelMode::On);
}
TEST_CASE("labels all parses as all") {
    CHECK(std::get<Label>(std::get<Command>(parse("labels all"))).mode == LabelMode::All);
}
TEST_CASE("labels off parses as off") {
    CHECK(std::get<Label>(std::get<Command>(parse("labels off"))).mode == LabelMode::Off);
}
TEST_CASE("labels without on or off shows its usage") {
    CHECK(usage(parse("labels")) ==
          "usage: labels off|on|active|all, labels auto|day|night, or labels card|radar");
    CHECK(usage(parse("labels on now")) ==
          "usage: labels off|on|active|all, labels auto|day|night, or labels card|radar");
}

TEST_CASE("labels active parses as active") {
    CHECK(std::get<Label>(std::get<Command>(parse("labels active"))).mode == LabelMode::Active);
}
TEST_CASE("labels's styles parse") {
    const auto style = [](const char* line) {
        return std::get<SetLabelStyle>(std::get<Command>(parse(line))).style;
    };
    CHECK(style("labels Radar") == LabelStyle::Radar);
    CHECK(style("label radar") == LabelStyle::Radar);
    CHECK(style("labels card") == LabelStyle::Card);
}
TEST_CASE("labels's looks parse") {
    const auto look = [](const char* line) {
        return std::get<SetLabelLook>(std::get<Command>(parse(line))).look;
    };
    CHECK(look("labels auto") == LabelLook::Auto);
    CHECK(look("labels day") == LabelLook::Day);
    CHECK(look("labels Night") == LabelLook::Night);
}

TEST_CASE("a dropped file's path imports it, however the terminal typed it") {
    const std::vector<std::pair<std::string, std::string>> cases{
        // Windows: quoted only with spaces in it.
        {R"(C:\Users\me\Downloads\views.zip)", R"(C:\Users\me\Downloads\views.zip)"},
        {R"("C:\My Files\views (1).zip")", R"(C:\My Files\views (1).zip)"},
        {R"(\\nas\share\views.zip)", R"(\\nas\share\views.zip)"},
        // Mac's Terminal: escaped, with a space after.
        {R"(/Users/me/My\ Files/views\ \(1\).zip )", "/Users/me/My Files/views (1).zip"},
        // Linux: quoted.
        {R"('/home/me/My Files/it'\''s.zip' )", "/home/me/My Files/it's.zip"},
        {"/home/me/Jos\u00e9.zip", "/home/me/Jos\u00e9.zip"},
    };
    for (const auto& [typed, path] : cases) {
        CAPTURE(typed);
        CHECK(std::get<ImportViews>(std::get<Command>(parse(typed))).path == path);
    }
}

TEST_CASE("position import takes a path, with spaces or quotes") {
    for (const char* typed : {R"(position import C:\My Files\v.zip)", R"(POS Import "C:\My Files\v.zip" )"}) {
        CAPTURE(typed);
        CHECK(std::get<ImportViews>(std::get<Command>(parse(typed))).path == R"(C:\My Files\v.zip)");
    }
}

TEST_CASE("position import without a file shows its usage") {
    CHECK(usage(parse("position import ")).starts_with("usage: position import <zip file>"));
}

TEST_CASE("position export takes an airport, all, or neither") {
    const auto exported = [](const char* typed) {
        return std::get<ExportViews>(std::get<Command>(parse(typed)));
    };
    CHECK(exported("position export egll").icao->value() == "EGLL");
    CHECK(exported("position export ALL").all);
    CHECK_FALSE(exported("position export").all);
    CHECK_FALSE(exported("position export").icao.has_value());
    CHECK(usage(parse("position export tower")) == "usage: position export [ICAO], or position export all");
}
