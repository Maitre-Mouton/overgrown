// Tests of the free trial, the licence key and the update notice, with a made-up clock, key server and website.
// The rules they guard: the trial starts when someone opens the plugin, nobody is cut off in the
// middle of a session, nobody who paid is ever locked out by an outage, and the website isn't asked
// about updates again and again.
//
// Usage: overgrow_licence_tests           offline
//        overgrow_licence_tests --live    also asks the real key server about a key that doesn't exist

#include "Licence.h"
#include "Updates.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <functional>
#include <thread>
#include <vector>

using overgrow::Licence;
using overgrow::Updates;
using Mode = Licence::Mode;
using Edition = Licence::Edition;

namespace
{
int gFailures = 0;

void check (bool ok, const juce::String& what)
{
    std::printf ("  [%s] %s\n", ok ? " ok " : "FAIL", what.toRawUTF8());
    if (! ok)
        ++gFailures;
}

void section (const char* name) { std::printf ("\n%s\n", name); }

constexpr double kDays = 24.0 * 60.0 * 60.0 * 1000.0;
const char* const kOrg = "11111111-2222-4333-8444-555555555555";
const char* const kClassic = "aaaaaaaa-0000-4000-8000-000000000001";
const char* const kGenerative = "aaaaaaaa-0000-4000-8000-000000000002";
const char* const kKey = "OVERGROWN-1C285B2D-6CE6-4BC7-B8BE-ADB6A7E304DA";

struct Request
{
    juce::String url, json;
    juce::String action() const { return url.fromLastOccurrenceOf ("/", false, false); }
    juce::var body() const { return juce::JSON::parse (json); }
};

class FakeServer : public Licence::Transport
{
public:
    Licence::Reply post (const juce::String& url, const juce::String& json) override
    {
        std::unique_lock lock (mutex);
        requests.push_back ({ url, json });
        if (hang)
            wake.wait (lock, [this] { return cancelled; });
        return cancelled ? Licence::Reply() : answer (requests.back());
    }
    void cancel() override
    {
        const std::scoped_lock lock (mutex);
        cancelled = true;
        wake.notify_all();
    }
    size_t count() const
    {
        const std::scoped_lock lock (mutex);
        return requests.size();
    }

    mutable std::mutex mutex;
    std::condition_variable wake;
    std::vector<Request> requests;
    std::function<Licence::Reply (const Request&)> answer = [] (const Request&) { return Licence::Reply(); };
    bool hang = false, cancelled = false;
};

// Answers as documented at https://polar.sh/docs/features/benefits/license-keys
Licence::Reply activated (const char* benefit)
{
    return { 200, juce::String (R"({"id":"act-1","license_key_id":"lk-1","label":"macOS","meta":{},"created_at":"2026-12-26T19:00:00Z","modified_at":null,)")
                      + R"("license_key":{"id":"lk-1","organization_id":")" + kOrg + R"(","benefit_id":")" + benefit
                      + R"(","key":")" + kKey + R"(","display_key":"****-E304DA","status":"granted","limit_activations":3,"usage":0,"expires_at":null}})" };
}
Licence::Reply valid (const char* benefit)
{
    return { 200, juce::String (R"({"id":"lk-1","organization_id":")") + kOrg + R"(","benefit_id":")" + benefit + R"(","key":")" + kKey
                      + R"(","status":"granted","limit_activations":3,"expires_at":null,"activation":{"id":"act-1"}})" };
}
const Licence::Reply kNotFound { 404, R"({"error":"ResourceNotFound","detail":"Not found"})" };
const Licence::Reply kLimit { 403, R"({"error":"NotPermitted","detail":"License key activation limit already reached"})" };
const Licence::Reply kRevoked { 403, R"({"error":"NotPermitted","detail":"License key is no longer active."})" };

/** One computer: a clock, a home folder and a key server. */
struct Computer
{
    Computer()
    {
        folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("overgrown_licence_test", {}, false);
    }
    ~Computer() { folder.deleteRecursively(); }

    /** The plugin gets loaded in a host. */
    std::unique_ptr<Licence> load (const juce::String& machine = "mac-one")
    {
        Licence::Options o;
        o.enabled = true;
        o.trialDays = 7.0;
        o.server = "https://keys.example";
        o.organisation = kOrg;
        o.classicBenefit = kClassic;
        o.generativeBenefit = kGenerative;
        o.buyUrl = "https://overgrown.example/#buy";
        o.file = file();
        o.machine = machine;
        server = std::make_shared<FakeServer>();
        server->answer = [this] (const Request& r) { return answer (r); };
        o.transport = server;
        o.now = [this] { return time.load(); };
        return std::make_unique<Licence> (o);
    }
    juce::File file() const { return folder.getChildFile ("Overgrown/licence.json"); }
    void pass (double days) { time += static_cast<juce::int64> (days * kDays); }

    juce::File folder;
    std::atomic<juce::int64> time { 1798300000000LL }; // late December 2026
    std::function<Licence::Reply (const Request&)> answer = [] (const Request&) { return Licence::Reply(); };
    std::shared_ptr<FakeServer> server; // of the last load()
};

/** Waits for the key server's answer to be dealt with. */
Licence::Status settle (const Licence& licence)
{
    for (int i = 0; i < 2000 && licence.getStatus().busy; ++i)
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    return licence.getStatus();
}

void unlock (Computer& mac, Licence& licence, const char* benefit = kClassic)
{
    mac.answer = [benefit] (const Request&) { return activated (benefit); };
    licence.activate (kKey);
    settle (licence);
}

//==============================================================================
void testOpenBuild()
{
    section ("A build without licensing (betas)");
    Computer mac;
    Licence::Options o;
    o.file = mac.file();
    o.transport = std::make_shared<FakeServer>();
    Licence licence (o);
    licence.editorOpened();
    licence.refresh();
    licence.activate (kKey);
    const auto s = licence.getStatus();
    check (s.mode == Mode::Open && ! s.locked && licence.aiAllowed(), "everything is unlocked");
    check (! mac.file().exists(), "nothing is written to the disk");
    check (static_cast<FakeServer*> (o.transport.get())->count() == 0, "nothing is sent");
   #if ! OVERGROW_LICENSING
    check (Licence::Options::fromBuild().enabled == false, "this build has licensing off");
   #endif
}

void testBetaWithALastDay()
{
    section ("A free beta with a last day");
    Computer mac;
    const auto load = [&mac] (const char* lastDay = "2027-06-30")
    {
        Licence::Options o;
        o.betaEnds = lastDay;
        o.file = mac.file();
        mac.server = std::make_shared<FakeServer>();
        o.transport = mac.server;
        o.now = [&mac] { return mac.time.load(); };
        return std::make_unique<Licence> (o);
    };
    const auto travelTo = [&mac] (const char* moment) { mac.time = juce::Time::fromISO8601 (moment).toMilliseconds(); };

    travelTo ("2026-12-27T12:00:00Z");
    auto licence = load();
    licence->editorOpened();
    auto s = licence->getStatus();
    check (s.mode == Mode::Beta && ! s.locked && licence->aiAllowed(), "everything is open");
    check (s.lastDay == "30 June 2027" && std::abs (s.daysLeft - 185.5) < 0.01, "until " + s.lastDay + ", in " + juce::String (s.daysLeft, 1) + " days");

    travelTo ("2027-06-30T23:59:00Z");
    licence = load();
    check (licence->getStatus().mode == Mode::Beta && ! licence->isLocked(), "still open on the last evening");
    travelTo ("2027-07-01T00:01:00Z");
    licence->refresh();
    licence->editorOpened();
    check (licence->getStatus().mode == Mode::BetaOver && ! licence->isLocked(), "it ends that night, but not in the middle of a session");
    licence = load();
    check (licence->getStatus().mode == Mode::BetaOver && licence->isLocked(), "asleep the next time the plugin is loaded");

    licence->activate (kKey);
    licence->deactivate();
    check (! mac.file().exists() && mac.server->count() == 0, "nothing is written to the disk, nothing is sent");
    check (load ("")->getStatus().mode == Mode::Open && load ("someday")->getStatus().mode == Mode::Open, "without a date it never ends");
}

void testTrial()
{
    section ("Trial");
    Computer mac;
    {
        auto scan = mac.load();
        check (scan->getStatus().mode == Mode::Fresh && ! mac.file().exists(), "a host scanning the plugin doesn't start it");
        check (! scan->isLocked(), "nor is it locked");
    }
    mac.pass (30.0);

    auto licence = mac.load();
    licence->editorOpened();
    auto s = licence->getStatus();
    check (s.mode == Mode::Trial && s.daysLeft > 6.99 && s.daysLeft <= 7.0, "it starts when the window opens, with 7 days");
    check (licence->aiAllowed(), "AI sounds are part of it");
    mac.pass (3.0);
    licence->editorOpened();
    check (std::abs (licence->getStatus().daysLeft - 4.0) < 0.01, "opening the window again doesn't restart it (4 days left after 3)");

    mac.pass (3.9);
    licence = mac.load();
    check (licence->getStatus().mode == Mode::Trial && ! licence->isLocked(), "still open after 6.9 days");
    mac.pass (0.2);
    licence->refresh();
    s = licence->getStatus();
    check (s.mode == Mode::TrialOver && ! s.locked && ! licence->isLocked(), "it ends after 7 days, but not in the middle of a session");
    licence->editorOpened();
    check (! licence->isLocked(), "nor when the window is opened again");

    licence = mac.load();
    check (licence->isLocked() && licence->getStatus().mode == Mode::TrialOver, "locked the next time the plugin is loaded");
    mac.pass (-6.0);
    licence = mac.load();
    check (licence->isLocked(), "turning the clock back doesn't bring it back");
    check (mac.server->count() == 0, "a trial never goes online");

    // Someone edits the file, or it gets damaged.
    for (const auto* text : { "{\"trial\":{\"start\":9999999999999,\"seen\":9999999999999,\"seal\":\"abc\"}}", "not json", "", "[1,2]", "{\"trial\":5,\"licence\":[]}" })
    {
        mac.file().replaceWithText (text);
        licence = mac.load();
        check (licence->getStatus().mode == Mode::Fresh && ! licence->isLocked(), juce::String ("a damaged file is ignored: ") + text);
    }
}

void testUnlocking()
{
    section ("Unlocking");
    Computer mac;
    auto licence = mac.load();
    licence->editorOpened();
    mac.pass (8.0);
    licence = mac.load();
    check (licence->isLocked(), "(the trial is over)");

    unlock (mac, *licence, kGenerative);
    auto s = licence->getStatus();
    check (s.mode == Mode::Licensed && s.edition == Edition::Generative && ! licence->isLocked(), "a good key unlocks at once");
    check (! s.failed && s.message.isNotEmpty() && ! s.busy, "and says so: " + s.message);
    check (licence->aiAllowed(), "the Generative Edition has AI sounds");

    const auto request = mac.server->requests.back();
    const auto body = request.body();
    check (request.url == "https://keys.example/v1/customer-portal/license-keys/activate", "asked the right address");
    check (body["key"].toString() == kKey && body["organization_id"].toString() == kOrg, "with the key and the shop");
    check (! request.json.containsIgnoreCase (juce::SystemStats::getComputerName()) && ! request.json.contains ("mac-one")
               && body.getDynamicObject()->getProperties().size() == 3,
           "and nothing personal (label: " + body["label"].toString() + ")");

    mac.pass (5.0);
    licence = mac.load();
    s = licence->getStatus();
    check (s.mode == Mode::Licensed && s.edition == Edition::Generative && s.key == kKey, "still unlocked the next time");
    check (mac.server->count() == 0, "without going online");

    Computer other;
    auto classic = other.load();
    unlock (other, *classic, kClassic);
    check (classic->getStatus().edition == Edition::Classic && ! classic->aiAllowed(), "the Classic edition has no AI sounds");
    unlock (other, *classic, kGenerative);
    check (classic->getStatus().edition == Edition::Generative && classic->aiAllowed(), "a Generative key upgrades it on the spot");

    // The home folder moves to a new Mac.
    auto moved = other.load ("mac-two");
    s = moved->getStatus();
    check (s.mode != Mode::Licensed && s.key == kKey, "a file copied to another Mac doesn't unlock it, but the key is there to use");
}

void testRefusals()
{
    section ("Keys that don't work");
    struct Case { const char* what; Licence::Reply reply; const char* expect; };
    const Case cases[] {
        { "a key that doesn't exist", kNotFound, "doesn't exist" },
        { "a mistyped key", { 422, R"({"detail":[{"loc":["body","key"],"msg":"bad","type":"value_error"}]})" }, "doesn't exist" },
        { "a key used on too many Macs", kLimit, "all its Macs" },
        { "a refunded key", kRevoked, "isn't active" },
        { "offline", {}, "online" },
        { "the server is down", { 503, "<html>oops</html>" }, "bad day" },
        { "the address changed", { 404, R"({"detail":"Not Found"})" }, "bad day" },
        { "a wifi login page", { 200, "<html>Welcome to Hotel Wifi</html>" }, "bad day" },
        { "a key for another product", activated ("bbbbbbbb-0000-4000-8000-000000000009"), "something else" },
    };
    for (const auto& c : cases)
    {
        Computer mac;
        auto licence = mac.load();
        licence->editorOpened();
        mac.pass (8.0);
        licence = mac.load();
        mac.answer = [&c] (const Request& r) { return r.action() == "deactivate" ? Licence::Reply { 204, {} } : c.reply; };
        licence->activate (kKey);
        const auto s = settle (*licence);
        check (s.mode == Mode::TrialOver && s.locked && s.failed && s.message.contains (c.expect), juce::String (c.what) + ": " + s.message);
        if (juce::String (c.expect) == "something else")
            check (mac.server->requests.back().action() == "deactivate", "  and its place is given back");
    }
    {
        Computer mac;
        auto licence = mac.load();
        licence->activate ({});
        check (licence->getStatus().failed && mac.server->count() == 0, "nothing copied: " + licence->getStatus().message);
    }

    section ("Finding the key in what was copied");
    const juce::String key (kKey);
    for (const auto& text : { key, "  " + key + "\n", "Your license key: " + key + " (3 Macs)", "\"" + key + "\"" })
        check (Licence::findKey (text) == key, text.trim().replace ("\n", " "));
    for (const auto* text : { "", "hello", "https://overgrown.example/buy", "a sentence with no key in it at all" })
        check (Licence::findKey (text).isEmpty(), juce::String ("no key in \"") + text + "\"");
}

void testChecks()
{
    section ("Looking the key up again");
    Computer mac;
    auto licence = mac.load();
    unlock (mac, *licence);

    auto loadAfter = [&] (double days, Licence::Reply reply)
    {
        licence.reset();
        mac.pass (days);
        mac.answer = [reply] (const Request&) { return reply; };
        licence = mac.load();
        return settle (*licence);
    };

    loadAfter (29.0, kNotFound);
    check (mac.server->count() == 0, "not in the first month");
    auto s = loadAfter (2.0, valid (kClassic));
    check (mac.server->count() == 1 && mac.server->requests[0].action() == "validate", "once after a month");
    check (mac.server->requests[0].body()["activation_id"].toString() == "act-1", "for this Mac");
    check (s.mode == Mode::Licensed, "yes: still unlocked");

    for (const auto& reply : { Licence::Reply(), Licence::Reply { 500, "" }, Licence::Reply { 404, R"({"detail":"Not Found"})" },
                               Licence::Reply { 200, "<html>Hotel Wifi</html>" }, Licence::Reply { 410, "gone" } })
    {
        s = loadAfter (40.0, reply);
        check (s.mode == Mode::Licensed && mac.server->count() == 1,
               "offline, outage or moved address (" + juce::String (reply.status) + "): still unlocked");
    }
    s = loadAfter (3650.0, Licence::Reply());
    check (s.mode == Mode::Licensed && ! licence->isLocked(), "ten years offline: still unlocked");

    s = loadAfter (31.0, kNotFound);
    check (s.mode == Mode::Licensed, "a first \"no\" is not believed");
    s = loadAfter (0.1, kNotFound);
    check (s.mode == Mode::Licensed && mac.server->count() == 0, "it asks again the next day, not right away");
    s = loadAfter (1.0, valid (kClassic));
    check (s.mode == Mode::Licensed && mac.server->count() == 1, "a mistake: the next day it says yes");
    loadAfter (31.0, kNotFound);
    s = loadAfter (1.0, kNotFound);
    check (s.mode != Mode::Licensed && ! licence->isLocked(), "refunded: two \"no\" a day apart, and even then not mid-session");

    // This Mac unlocked without a trial first, so it still gets one.
    licence = mac.load();
    check (licence->getStatus().mode == Mode::Fresh, "a refunded key falls back to the trial, if it was never used");
}

void testUnlinking()
{
    section ("Moving to another Mac");
    Computer mac;
    auto licence = mac.load();
    licence->editorOpened();
    unlock (mac, *licence);
    mac.pass (20.0);
    licence = mac.load();

    mac.answer = [] (const Request&) { return Licence::Reply(); };
    licence->deactivate();
    auto s = settle (*licence);
    check (s.mode == Mode::Licensed && s.failed, "offline, this Mac keeps its key: " + s.message);

    mac.answer = [] (const Request&) { return Licence::Reply { 204, {} }; };
    licence->deactivate();
    s = settle (*licence);
    const auto request = mac.server->requests.back();
    check (request.action() == "deactivate" && request.body()["activation_id"].toString() == "act-1", "asks to unlink this Mac");
    check (s.mode == Mode::TrialOver && s.locked && s.key.isEmpty(), "unlinked: locked at once, and the key is gone from it");
    check (! mac.file().loadFileAsString().contains (kKey), "also from the disk");
}

void testTwoHosts()
{
    section ("Two hosts at once");
    Computer mac;
    auto live = mac.load();
    live->editorOpened();
    mac.pass (8.0);
    live = mac.load();
    auto logic = mac.load();
    check (live->isLocked() && logic->isLocked(), "(the trial is over in both)");
    unlock (mac, *live); // `mac.server` is Logic's, but both answer the same
    check (! live->isLocked() && logic->isLocked(), "unlocked in one");
    logic->refresh();
    check (! logic->isLocked() && logic->getStatus().mode == Mode::Licensed, "and the other notices");
}

void testClosingWhileAsking()
{
    section ("Closing the host while the key server is slow");
    Computer mac;
    auto licence = mac.load();
    mac.server->hang = true;
    licence->activate (kKey);
    for (int i = 0; i < 2000 && mac.server->count() == 0; ++i)
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    check (licence->getStatus().busy, "waiting for an answer");
    const auto start = std::chrono::steady_clock::now();
    licence.reset();
    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - start).count();
    check (ms < 500.0, "closes right away (" + juce::String (ms, 1) + " ms)");
    check (mac.load()->getStatus().mode == Mode::Fresh, "and nothing half-done is left behind");
}

//==============================================================================
/** A website on this computer: whatever is asked, it answers with the same page. */
class TinySite
{
public:
    TinySite()
    {
        listener.createListener (0, "127.0.0.1");
        address = "http://127.0.0.1:" + juce::String (listener.getBoundPort()) + "/overgrown/version.json";
        thread = std::thread ([this] { serve(); });
    }
    ~TinySite()
    {
        closing = true;
        listener.close();
        thread.join();
    }
    void answer (int newStatus, const juce::String& newPage)
    {
        const std::scoped_lock lock (mutex);
        status = newStatus;
        page = newPage;
    }
    juce::String lastRequest() const
    {
        const std::scoped_lock lock (mutex);
        return request;
    }

    juce::String address;
    std::atomic<int> visits { 0 };
    std::atomic<bool> hang { false }, closing { false };

private:
    void serve()
    {
        while (! closing)
        {
            const std::unique_ptr<juce::StreamingSocket> visitor (listener.waitForNextConnection());
            if (visitor == nullptr || closing)
                continue;
            juce::String asked;
            char buffer[1024];
            while (! asked.contains ("\r\n\r\n") && visitor->waitUntilReady (true, 2000) == 1)
            {
                const int got = visitor->read (buffer, sizeof buffer, false);
                if (got <= 0)
                    break;
                asked += juce::String::fromUTF8 (buffer, got);
            }
            juce::String reply;
            {
                const std::scoped_lock lock (mutex);
                request = asked;
                reply = "HTTP/1.1 " + juce::String (status) + " Whatever\r\nContent-Type: application/json\r\nContent-Length: "
                      + juce::String (page.getNumBytesAsUTF8()) + "\r\nConnection: close\r\n\r\n" + page;
            }
            ++visits;
            while (hang && ! closing)
                std::this_thread::sleep_for (std::chrono::milliseconds (1));
            visitor->write (reply.toRawUTF8(), static_cast<int> (reply.getNumBytesAsUTF8()));
        }
    }

    juce::StreamingSocket listener;
    mutable std::mutex mutex;
    int status = 200;
    juce::String page, request;
    std::thread thread;
};

void testUpdateNotice()
{
    section ("Hearing about a new version");
    const auto newer = [] (const char* current, const char* latest)
    {
        Updates::Options o;
        o.current = current;
        o.latest = latest;
        return Updates (o).newer();
    };
    check (newer ("0.2.0", "0.2.1") == "0.2.1" && newer ("0.9.0", "0.10.0") == "0.10.0" && newer ("0.9.9", "1.0") == "1.0", "a higher version is news");
    check (newer ("0.2.0", "0.2.0").isEmpty() && newer ("0.10.0", "0.9.9").isEmpty() && newer ("1.0.0", "1").isEmpty(), "the same one or an older one isn't");
    check (newer ("0.2.0", "").isEmpty() && newer ("0.2.0", "9.9.9 (beta)").isEmpty() && newer ("0.2.0", "9..9").isEmpty()
               && newer ("0.2.0", "1.2.3.4").isEmpty() && newer ("0.2.0", "99999999999999999999").isEmpty(),
           "nor is anything that doesn't look like a version");

    TinySite site;
    site.answer (200, R"({ "version": "0.3.0" })");
    double hours = 1000.0;
    Updates::Options o;
    o.url = site.address;
    o.current = "0.2.0";
    o.now = [&hours] { return hours * 60.0 * 60.0 * 1000.0; };

    // Opens the window for a while, like the editor does: refresh() again and again.
    const auto lookAround = [] (Updates& updates)
    {
        for (int i = 0; i < 300; ++i)
        {
            updates.refresh();
            std::this_thread::sleep_for (std::chrono::milliseconds (1));
        }
    };
    {
        Updates updates (o);
        check (site.visits == 0 && updates.newer().isEmpty(), "nothing is asked before the window opens");
        lookAround (updates);
        check (updates.newer() == "0.3.0", "0.3.0 is out: " + updates.newer());
        check (updates.page() == site.address.replace ("version.json", "#updates"), "it is on the page next to that file: " + updates.page());
        check (site.visits == 1, "one look is enough for the day (" + juce::String (site.visits.load()) + ")");
        const auto request = site.lastRequest();
        check (request.startsWith ("GET /overgrown/version.json ") && request.contains ("User-Agent: Overgrown\r\n"),
               "it only asks for the file, and doesn't say from which program");
        hours += 23.0;
        lookAround (updates);
        check (site.visits == 1, "not again within a day");
        site.answer (200, R"({ "version": "0.4.0" })");
        hours += 1.0;
        lookAround (updates);
        check (site.visits == 2 && updates.newer() == "0.4.0", "a day later it looks again: " + updates.newer());
    }
    {
        site.answer (500, R"({ "version": "0.5.0" })");
        Updates updates (o);
        const int before = site.visits;
        lookAround (updates);
        check (site.visits == before + 1 && updates.newer().isEmpty(), "the site is broken: nothing is shown");
        site.answer (200, "<html>Welcome to the airport Wi-Fi</html>");
        hours += 1.0;
        lookAround (updates);
        check (site.visits == before + 2 && updates.newer().isEmpty(), "an hour later it tries again. a page that isn't ours: still nothing");
        site.answer (200, R"({ "version": "0.2.0" })");
        hours += 1.0;
        lookAround (updates);
        check (site.visits == before + 3 && updates.newer().isEmpty(), "this is the latest version: nothing to say");
    }
    {
        // The betas: GitHub's list of releases.
        auto github = o;
        github.page = "https://github.com/someone/overgrown/releases";
        const auto seen = [&] (const char* releases)
        {
            site.answer (200, releases);
            Updates updates (github);
            lookAround (updates);
            return updates.newer();
        };
        check (seen (R"([ { "tag_name": "v0.3.0-beta", "name": "Overgrown 0.3.0 beta", "draft": false, "prerelease": true, "body": "version 9.9.9" } ])") == "0.3.0",
               "a new beta on GitHub");
        check (seen (R"([ { "tag_name": "v1.0" }, { "tag_name": "v0.3.0-beta" } ])") == "1.0", "the newest one comes first");
        check (seen (R"([ { "tag_name": "v0.2.0-beta" } ])").isEmpty() && seen (R"([ { "tag_name": "v0.1.1-beta" } ])").isEmpty(), "this beta, or the one before: nothing to say");
        check (seen ("[]").isEmpty() && seen (R"([ "v0.3.0" ])").isEmpty() && seen (R"([ { "tag_name": "more-birds" } ])").isEmpty() && seen (R"([ {} ])").isEmpty(),
               "no release, or something else entirely: nothing either");
        check (Updates (github).page() == github.page, "the button leads to the releases");
    }
    {
        site.hang = true;
        const int before = site.visits;
        auto updates = std::make_unique<Updates> (o);
        updates->refresh();
        for (int i = 0; i < 2000 && site.visits == before; ++i)
            std::this_thread::sleep_for (std::chrono::milliseconds (1));
        const auto start = std::chrono::steady_clock::now();
        updates.reset();
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - start).count();
        check (site.visits == before + 1 && ms < 500.0, "closing the host while the site is slow: right away (" + juce::String (ms, 1) + " ms)");
    }
    {
        o.url = {};
        const int before = site.visits;
        Updates updates (o);
        lookAround (updates);
        check (site.visits == before && updates.newer().isEmpty(), "a build without an address never looks");
    }
}

void testLive()
{
    section ("The real key server");
    Computer mac;
    Licence::Options o;
    o.enabled = true;
    o.server = "https://api.polar.sh";
    o.organisation = kOrg;
    o.classicBenefit = kClassic;
    o.generativeBenefit = kGenerative;
    o.file = mac.file();
    Licence licence (o);
    licence.activate ("OVERGROWN-00000000-0000-4000-8000-000000000000");
    for (int i = 0; i < 20000 && licence.getStatus().busy; ++i)
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    const auto s = licence.getStatus();
    check (s.failed && s.message.contains ("doesn't exist"), "a made-up key is refused: " + s.message);

    section ("The real releases");
    Updates::Options u;
    u.url = "https://api.github.com/repos/Maitre-Mouton/overgrown/releases?per_page=1";
    u.current = "0.0.1";
    Updates updates (u);
    for (int i = 0; i < 20000 && updates.newer().isEmpty(); ++i)
    {
        updates.refresh();
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    }
    check (updates.newer().isNotEmpty(), "the latest one on GitHub: " + updates.newer());
}
} // namespace

int main (int argc, char* argv[])
{
    testOpenBuild();
    testBetaWithALastDay();
    testTrial();
    testUnlocking();
    testRefusals();
    testChecks();
    testUnlinking();
    testTwoHosts();
    testClosingWhileAsking();
    testUpdateNotice();
    if (argc > 1 && juce::String (argv[1]) == "--live")
        testLive();
    std::printf ("\n%s (%d failure%s)\n", gFailures == 0 ? "PASSED" : "FAILED", gFailures, gFailures == 1 ? "" : "s");
    return gFailures == 0 ? 0 : 1;
}
