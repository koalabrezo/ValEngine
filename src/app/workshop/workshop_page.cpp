#include "app/workshop/workshop_page.h"
#include "app/menu/skin_pictures.h"
#include "game/ui/language.h"
#include "workshop/shared.h"
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <thread>

using workshop::Item;
using workshop::Kind;
using workshop::withSongs;
using Entry = workshop::Library::Entry;
using State = workshop::Library::State;

namespace {
    constexpr float kSide = 76, kListX = 476, kTop = MenuKit::kUnderSubtabs, kBottom = MenuKit::kBottom;
    constexpr size_t kPicturesKept = 90;
    constexpr uint64_t kLimits[]{2, 5, 10, 20, 0};  // GB; 0: none

    std::string many(size_t n, const std::string& what) { return std::to_string(n) + ' ' + what; }
    std::string sizeText(uint64_t bytes) {
        char b[32];
        const double mega = double(bytes) / (1 << 20);
        if (mega >= 1000) std::snprintf(b, sizeof b, "%.1f GB", mega / 1024);
        else std::snprintf(b, sizeof b, mega < 10 ? "%.1f MB" : "%.0f MB", mega);
        return b;
    }
    bool has(const std::string& text, const std::string& word) { return upperCase(text).find(upperCase(word)) != std::string::npos; }
}

template <class T> void Slow<T>::start(std::function<T()> work) {
    box_ = std::make_shared<Box>();
    std::thread([box = box_, work = std::move(work)] {
        T r = work();
        const std::lock_guard lock(box->mutex);
        box->result = std::move(r);
    }).detach();
}

template <class T> std::optional<T> Slow<T>::take() {
    if (!box_) return {};
    std::optional<T> r;
    {
        const std::lock_guard lock(box_->mutex);
        if (!box_->result) return {};
        r = std::move(box_->result);
    }
    box_.reset();
    return r;
}

HudImage WorkshopPage::imageOf(ID3D11Device* device, const workshop::Pixels& pixels) {
    TextureCpu t{87, 0, pixels.w, pixels.h, {pixels.bytes}};
    addSmaller(t);
    HudImage image;
    image.view = createTextures(device, {t})[0];
    image.w = float(pixels.w);
    image.h = float(pixels.h);
    return image;
}

const HudImage* WorkshopPage::picture(const std::string& url) {
    if (url.empty()) return nullptr;
    Shown& p = pictures_[url];
    p.frame = ImGui::GetFrameCount();
    if (!p.asked) {
        p.asked = true;
        p.job.start([library = library_, url] { return workshop::openPicture(library->picture(url)); });
    }
    return p.image.view ? &p.image : nullptr;
}

std::string WorkshopPage::mapName(const Local& local, const std::string& file) {
    for (const auto& [f, name] : local.maps)
        if (f == file) return name;
    return upperCase(file);
}

std::string WorkshopPage::about(const Local& local, const Item& i) {
    if (i.kind == Kind::Other) return tr("NEEDS A NEWER VERSION OF THE GAME");
    if (i.kind == Kind::Song) return tr("SONG, ") + sizeText(i.size());
    return mapName(local, i.map) + (i.defense ? tr(", DEFENSE, ") : tr(", ATTACK, ")) + many(size_t(i.parts), i.defense ? tr(i.parts == 1 ? "path" : "paths") : tr(i.parts == 1 ? "place" : "places"));
}

std::string WorkshopPage::stateOf(const Entry& e) {
    switch (e.state) {
        case State::Waiting: return tr("WAITING");
        case State::Downloading: return std::to_string(e.done * 100 / std::max<uint64_t>(1, e.item.size())) + "%";
        case State::Freed: return tr("VIDEO FREED");
        case State::Failed: return tr("NOT DOWNLOADED");
        default: return e.hasNew ? tr("NEW VERSION") : e.keep ? tr("KEPT") : tr("SUBSCRIBED");
    }
}

const Entry* WorkshopPage::entryOf(const std::string& key) const {
    const auto i = std::find_if(view_.entries.begin(), view_.entries.end(), [&](const Entry& e) { return e.item.key() == key; });
    return i == view_.entries.end() ? nullptr : &*i;
}

// As its list has it now; or, when it is not there any more, as it was chosen.
const Item* WorkshopPage::itemOf(const std::string& key) const {
    for (const Item& i : view_.items)
        if (i.key() == key) return &i;
    const Entry* e = entryOf(key);
    return e ? &e->item : nullptr;
}

void WorkshopPage::addPictures(const std::vector<std::filesystem::path>& files) {
    readies_.start([files] {
        Ready r;
        for (const auto& file : files) {
            auto p = workshop::readyToShare(file);
            auto seen = p ? workshop::openPicture(p->reduced) : std::nullopt;
            if (seen) r.pictures.emplace_back(std::move(*p), std::move(*seen));
            else r.failed++;
        }
        return r;
    });
}

// Takes what the other threads finished.
void WorkshopPage::poll(const Local& local) {
    if (!asked_) {
        asked_ = true;
        library_->refresh();
    }
    if (const unsigned now = library_->revision(); now != seen_) {
        seen_ = now;
        view_ = library_->view();
    }
    for (auto& [name, p] : pictures_)
        if (const auto r = p.job.take(); r && *r) p.image = imageOf(local.device, **r);
    while (pictures_.size() > kPicturesKept) {
        const auto oldest = std::min_element(pictures_.begin(), pictures_.end(), [](const auto& a, const auto& b) { return a.second.frame < b.second.frame; });
        if (oldest->second.frame >= ImGui::GetFrameCount() - 2) break;
        pictures_.erase(oldest);
    }
    if (const auto chosen = picker_.pollAll(); !chosen.empty()) addPictures(chosen);
    if (auto r = readies_.take()) {
        publishNotice_ = r->failed ? many(size_t(r->failed), tr(r->failed == 1 ? "file" : "files")) + tr(" could not be read as a picture.") : "";
        for (auto& [picture, pixels] : r->pictures) {
            if (chosen_.size() == workshop::kMostPictures) {
                publishNotice_ = tr("Only ") + std::to_string(workshop::kMostPictures) + tr(" pictures fit.");
                break;
            }
            chosen_.push_back({std::move(picture), imageOf(local.device, pixels)});
        }
    }
    if (auto r = publishes_.take()) {
        memory_ = std::move(r->memory);
        publishNotice_ = r->good ? many(size_t(r->good), tr(r->good == 1 ? "thing" : "things")) + (r->good == 1 ? tr(" is") : tr(" are")) + tr(" in the folder. What to put online is in the list.") : "";
        for (const auto& [title, why] : r->wrong) publishNotice_ += (publishNotice_.empty() ? "" : "\n") + title + ": " + tr(why);
        picks_.clear();
        filled_.clear();
        readPublished_ = false;
    }
}

// What a website asked to show.
void WorkshopPage::follow(MenuKit& kit, int& sub) {
    if (link_) {
        const auto known = [&](const std::string& a) { return std::any_of(view_.sources.begin(), view_.sources.end(), [&](const auto& s) { return s.address == a; }); };
        if (!known(link_->address)) {
            asks_ = *link_;
            link_.reset();
            kit.ask("add list");
        } else if (link_->item.empty()) {
            link_.reset();
            sub = Browse;
        } else if (const auto i = std::find_if(view_.items.begin(), view_.items.end(), [&](const Item& o) { return o.id == link_->item && workshop::sameOwner(o.source, link_->address); });
            i != view_.items.end()) {
            open_ = i->key();
            looking_ = 0;
            link_.reset();
        } else if (!view_.reading) link_.reset(), sub = Browse;  // it is not there any more
    }
    if (asks_.address.empty()) return;
    const size_t at = asks_.address.find("://") + 3;
    const std::string host = asks_.address.substr(at, asks_.address.find('/', at) - at);
    const std::string where = host == "github.com" ? asks_.address.substr(at, asks_.address.find("/releases/") - at) : host;
    if (kit.confirm("add list", tr("ADD THIS WORKSHOP"), tr("A website asks to add \"") + where + tr("\" to your links. Everything comes from GitHub, so who publishes does not see the address of your connection. Nobody checks what they publish. Only what you choose is downloaded."), tr("ADD"))) {
        library_->add(asks_.address);
        view_ = library_->view();
        link_ = asks_;
        if (link_->item.empty()) sub = Browse;
    }
}

void WorkshopPage::draw(MenuKit& kit, const Local& local, int& sub) {
    sub = std::clamp(sub, 0, int(Publish));
    poll(local);
    follow(kit, sub);
    if (!open_.empty() && !itemOf(open_)) open_.clear();
    if (!open_.empty()) return detail(kit, local);
    kit.subtabs({tr("BROWSE"), tr("SUBSCRIBED"), tr("LINKS"), tr("PUBLISH")}, sub);
    if (sub == Links) links(kit, local);
    else if (sub == Publish) publish(kit, local);
    else if (sub == Followed) followed(kit, local);
    else browse(kit, local);
}

void WorkshopPage::browse(MenuKit& kit, const Local& local) {
    kit.sideSearch(words_, sizeof words_);
    const ImVec2 size{396, 46};
    float y = 242;
    if (withSongs) kit.choice("kind", {44, y}, size, kind_, {tr("DRILLS AND SONGS"), tr("DRILLS"), tr("SONGS")});
    else y -= 54;
    if (kind_ != 2) {
        std::vector<std::string> maps{tr("EVERY MAP")};
        for (const auto& [file, name] : local.maps) maps.push_back(name);
        kit.choice("map", {44, y += 54}, size, map_, maps);
        kit.choice("side", {44, y += 54}, size, side_, {tr("ATTACK AND DEFENSE"), tr("ATTACK"), tr("DEFENSE")});
    }
    kit.choice("order", {44, y += 54}, size, order_, {tr("TRENDING"), tr("MOST VOTED"), tr("NEWEST"), tr("BY NAME")});
    kit.sideGap(y - 242 + 66);
    if (kit.side(view_.reading ? tr("READING...") : tr("REFRESH"), MenuKit::Look::Plain, !view_.reading)) library_->refresh();
    size_t silent = 0;
    for (const auto& s : view_.sources) silent += !s.error.empty();
    if (silent) kit.sideText(many(silent, tr(silent == 1 ? "link" : "links")) + tr(" did not answer. LINKS says which."));

    const std::string map = kind_ != 2 && map_ > 0 && map_ <= int(local.maps.size()) ? local.maps[size_t(map_ - 1)].first : "";
    const std::string words = workshop::clean(words_, sizeof words_);
    std::vector<const Item*> items;
    for (const Item& i : view_.items) {
        if (kind_ && i.kind != (kind_ == 1 ? Kind::Drill : Kind::Song)) continue;
        if ((!map.empty() && i.map != map) || (kind_ != 2 && side_ && (i.kind != Kind::Drill || i.defense != (side_ == 2)))) continue;
        if (!words.empty() && !has(i.title, words) && !has(i.author, words) && !has(i.about, words)) continue;
        items.push_back(&i);
    }
    workshop::sortBy(workshop::Order(order_), items);
    size_t best = 0;
    if (order_ == 0 && words.empty())
        while (best < std::min<size_t>(3, items.size()) && items[best]->week > 0) best++;
    cards(kit, local, items, view_.sources.empty() ? tr("There is no workshop here yet. In LINKS, add the one of a friend: what they publish shows up here.")
        : view_.reading && view_.items.empty() ? tr("Reading the lists...") : view_.items.empty() ? tr("Your links have nothing yet.") : tr("Nothing is like this."), best);
}

void WorkshopPage::followed(MenuKit& kit, const Local& local) {
    int updates = view_.updates ? 0 : 1;
    if (kit.choice("updates", {44, withSongs ? 334.f : kTop}, {396, 46}, updates, {tr("UPDATES BY ITSELF"), tr("ASKS BEFORE UPDATING")})) library_->updates(updates == 0);
    if (withSongs) room(kit);
    std::vector<const Item*> items;
    for (const Entry& e : view_.entries) items.push_back(itemOf(e.item.key()));  // as its list has it, with its votes
    cards(kit, local, items, tr("You are not subscribed to anything yet. What you choose in BROWSE is downloaded, and its new versions show here."));
}

// What the videos take on the disk.
void WorkshopPage::room(MenuKit& kit) {
    kit.sideTitle(tr("SPACE USED"), sizeText(view_.used));
    int limit = int(std::size(kLimits)) - 1;
    for (int k = 0; k < int(std::size(kLimits)); k++)
        if (kLimits[k] << 30 == view_.limit) limit = k;
    std::vector<std::string> names;
    for (const uint64_t g : kLimits) names.push_back(g ? tr("UP TO ") + std::to_string(g) + tr(" GB") : tr("NO LIMIT"));
    if (kit.choice("limit", {44, 280}, {396, 46}, limit, names)) library_->limit(kLimits[limit] << 30);
    kit.sideGap(138);
    const bool frees = std::any_of(view_.entries.begin(), view_.entries.end(), [](const Entry& e) { return e.item.kind == Kind::Song && e.state == State::Ready && !e.keep; });
    if (kit.side(tr("FREE SPACE"), MenuKit::Look::Plain, frees)) kit.ask("free space");
    kit.sideText(tr("When there is no more space, the videos you played the longest ago are deleted first. Their songs stay here, and the video comes back with a click. What you made yourself is never touched."));
    if (kit.confirm("free space", tr("FREE SPACE"), tr("Delete the videos of every song, except the ones you keep? The songs stay in the list, and a click downloads them again."), tr("FREE SPACE")))
        library_->freeSpace();
}

void WorkshopPage::cards(MenuKit& kit, const Local& local, const std::vector<const Item*>& items, const std::string& none, size_t best) {
    constexpr float kGap = 18;
    const float wide = kit.width() - kSide - kListX;
    const int columns = std::max(2, int((wide + kGap) / (320 + kGap)));
    const float across = (wide - kGap * float(columns - 1)) / float(columns), tall = across * 9 / 16 + 84;
    kit.beginArea("cards", {kListX, kTop}, {wide, kBottom - kTop});
    // three of this week make a row of their own, larger
    const size_t large = best == 3 && items.size() > 3 && columns > 3 ? 3 : 0;
    const float acrossLarge = (wide - kGap * 2) / 3, tallLarge = acrossLarge * 9 / 16 + 84, under = large ? tallLarge + kGap : 0;
    for (size_t k = 0; k < items.size(); k++) {
        const int n = int(k - large);
        const ImVec2 at = k < large ? ImVec2{kListX + (acrossLarge + kGap) * float(k), kit.areaTop()}
            : ImVec2{kListX + (across + kGap) * float(n % columns), kit.areaTop() + under + (tall + kGap) * float(n / columns)};
        const ImVec2 size = k < large ? ImVec2{acrossLarge, tallLarge} : ImVec2{across, tall};
        if (kit.shows(at.y, size.y)) card(kit, local, *items[k], at, size, k < best ? int(k) + 1 : 0);
    }
    if (items.empty()) kit.paragraph(HudArt::Regular, 11.5f, {kListX, kit.areaTop() + 4}, wide, none, MenuKit::cream(.65f));
    kit.endArea(under + (tall + kGap) * float((int(items.size() - large) + columns - 1) / columns));
}

void WorkshopPage::card(MenuKit& kit, const Local& local, const Item& i, ImVec2 at, ImVec2 size, int place) {
    HudArt& art = kit.art;
    const std::string key = i.key();
    ImGui::PushID(key.c_str());
    if (kit.zone("card", at, size)) {
        open_ = key;
        looking_ = 0;
    }
    ImGui::PopID();
    const float w = kit.warm(), light = .8f + .2f * w, high = size.x * 9 / 16;
    art.rect(at, size, MenuKit::dark(.9f));
    const HudImage* p = picture(i.cover.empty() && !i.pictures.empty() ? i.pictures[0] : i.cover);
    if (!p && i.kind == Kind::Drill) p = art.find("mode:" + i.map);  // its map, which is of this computer
    if (p) art.cover(p, at, {size.x, high}, {light, light, light}, 1 + .04f * w);
    if (place) {
        const std::string text = "#" + std::to_string(place) + tr(" THIS WEEK");
        const float wide = art.measure(HudArt::Medium, 9, text).x + 20;
        art.rect(at, {wide, 26}, MenuKit::green());
        kit.middle(HudArt::Medium, 9, {at.x + wide / 2, at.y + 13}, text, MenuKit::dark());
    }
    if (const Entry* e = entryOf(key)) {
        const std::string state = stateOf(*e);
        const float wide = art.measure(HudArt::Medium, 9, state).x + 20;
        const bool good = e->state == State::Ready;
        art.rect({at.x, at.y + high - 26}, {wide, 26}, good ? MenuKit::green() : MenuKit::dark(.9f));
        kit.middle(HudArt::Medium, 9, {at.x + wide / 2, at.y + high - 13}, state, good ? MenuKit::dark() : MenuKit::cream());
        if (e->state == State::Downloading)
            art.rect({at.x, at.y + high - 3}, {size.x * std::min(1.f, float(e->done) / float(std::max<uint64_t>(1, i.size()))), 3}, MenuKit::green());
    }
    art.text(HudArt::Medium, 12, {at.x + 14, at.y + high + 10}, kit.shortened(HudArt::Medium, 12, i.title, size.x - 28), MenuKit::cream());
    art.text(HudArt::Regular, 9.5f, {at.x + 14, at.y + high + 34}, kit.shortened(HudArt::Regular, 9.5f, about(local, i), size.x - 28), MenuKit::cream(.7f));
    float room = size.x - 28;
    if (!i.vote.empty()) {
        const std::string votes = many(size_t(i.votes), tr(i.votes == 1 ? "vote" : "votes"));
        const float w1 = art.measure(HudArt::Medium, 9.5f, votes).x;
        art.text(HudArt::Medium, 9.5f, {at.x + size.x - 14 - w1, at.y + high + 54}, votes, i.votes ? MenuKit::green() : MenuKit::cream(.5f));
        room -= w1 + 12;
    }
    if (!i.author.empty()) art.text(HudArt::Regular, 9.5f, {at.x + 14, at.y + high + 54}, kit.shortened(HudArt::Regular, 9.5f, tr("by ") + i.author, room), MenuKit::cream(.5f));
    if (w > .01f) art.rect(at, size, MenuKit::green(.05f * w + .1f * kit.held()));
    kit.cardEdge(at, size);
}

void WorkshopPage::detail(MenuKit& kit, const Local& local) {
    HudArt& art = kit.art;
    const Item i = *itemOf(open_);
    const Entry* const found = entryOf(open_);
    const Entry e = found ? *found : Entry{};
    constexpr float kTopY = 128, kThumb = 92, kGap = 24;
    const float all = kit.width() - 2 * kSide, wide = all * .64f, infoX = kSide + wide + 36, infoWide = all - wide - 36;
    const int n = int(i.pictures.size());
    const float high = kBottom - kTopY - (n > 1 ? kThumb + 14 : 0);

    // the picture, whole; a click on it goes to the next one
    const ImVec2 at{kSide, kTopY}, size{wide, high};
    art.rect(at, size, MenuKit::dark(.85f));
    if (n) {
        looking_ = std::min(looking_, size_t(n - 1));
        if (n > 1 && kit.zone("next", at, size)) looking_ = (looking_ + 1) % size_t(n);
        if (!ImGui::GetIO().WantTextInput && n > 1) {
            if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) looking_ = (looking_ + 1) % size_t(n);
            if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) looking_ = (looking_ + size_t(n) - 1) % size_t(n);
        }
        const HudImage* whole = picture(i.pictures[looking_]);
        kit.fit(whole || looking_ ? whole : picture(i.cover), at, size);
    } else if (i.cover.empty() && i.kind == Kind::Drill) art.cover(art.find("mode:" + i.map), at, size);
    else kit.fit(picture(i.cover), at, size);
    kit.border(at, size, MenuKit::cream(.25f));
    for (int k = 0; k < n && n > 1; k++) {
        const ImVec2 s{kThumb * 16 / 9, kThumb}, p{kSide + (s.x + 10) * float(k), kBottom - kThumb};
        ImGui::PushID(k);
        if (kit.zone("thumb", p, s)) looking_ = size_t(k);
        ImGui::PopID();
        const bool on = size_t(k) == looking_;
        const float light = on ? 1.f : .5f + .4f * kit.warm();
        art.rect(p, s, MenuKit::dark());
        art.cover(picture(i.pictures[size_t(k)]), p, s, {light, light, light});
        kit.border(p, s, on ? MenuKit::green() : MenuKit::cream(.3f));
    }

    float y = kTopY;
    y += kit.paragraph(HudArt::Title, 27, {infoX, y}, infoWide, i.title, MenuKit::cream()) + 8;
    art.text(HudArt::Medium, 11, {infoX, y}, kit.shortened(HudArt::Medium, 11, about(local, i), infoWide), MenuKit::green());
    y += 26;
    if (!i.author.empty()) art.text(HudArt::Regular, 11, {infoX, y}, tr("by ") + i.author, MenuKit::cream(.6f));
    if (const int votes = i.votes + i.against; !i.vote.empty()) {
        y += 26;
        art.text(HudArt::Medium, 11, {infoX, y}, !votes ? tr("NOBODY VOTED YET") : std::to_string((100 * i.votes + votes / 2) / votes) + tr("% LIKE IT, ") + std::to_string(votes) + (votes == 1 ? tr(" VOTE") : tr(" VOTES"))
            + (i.week ? ", " + std::to_string(i.week) + tr(" THIS WEEK") : ""), MenuKit::cream(.85f));
    }
    y += 38;

    const bool song = i.kind == Kind::Song, busy = found && (e.state == State::Waiting || e.state == State::Downloading), ready = found && e.state == State::Ready;
    const std::string cannot = ready ? local.plays(e) : "";
    std::string told;
    if (i.kind == Kind::Other) told = tr("This version of the game does not know what this is. Update it to play it.");
    else if (!e.error.empty()) told = tr(e.error);
    else if (e.state == State::Downloading) told = sizeText(e.done) + tr(" of ") + sizeText(i.size()) + ".";
    else if (e.state == State::Waiting && found) told = tr("It waits for the others.");
    else if (found && e.state == State::Freed) told = tr("Its video was deleted to make room. ") + sizeText(i.video.size) + tr(" to download again.");
    else if (e.hasNew) told = tr("Its author published another version.");
    else told = cannot;
    constexpr float kStep = 62;
    const bool older = ready && e.hasNew;  // the one that is here can be played too
    const int rows = (!found ? 1 : song ? 3 : 2) + older + !i.vote.empty();
    const float first = kBottom - 54 - kStep * float(rows - 1), notice = first - 70;
    kit.beginArea("about", {infoX, y}, {infoWide, notice - y - kGap / 2});
    kit.endArea(kit.paragraph(HudArt::Regular, 11.5f, {infoX, kit.areaTop()}, infoWide - 8, i.about.empty() ? tr("No description.") : i.about, MenuKit::cream(.85f)) + 4);
    if (!told.empty()) kit.paragraph(HudArt::Regular, 11, {infoX, notice}, infoWide, told, MenuKit::cream(.8f));

    const ImVec2 button{infoWide, 54};
    if (!i.vote.empty()) {
        if (kit.button(tr("VOTE"), {infoX, kBottom - 54 - (found ? kStep : 0)}, button)) kit.ask("vote");
        if (kit.confirm("vote", tr("VOTE"), tr("Your browser opens its page in GitHub. Put a thumb up or down under the text, with your account, which is free: one vote for each. It counts here in some hours, when the website counts them."), tr("OPEN THE PAGE"))) local.browser(i.vote);
    }
    if (!found) {
        if (kit.button(song ? (tr("SUBSCRIBE, ") + sizeText(i.size())).c_str() : tr("SUBSCRIBE"), {infoX, first}, button, MenuKit::Look::Green, i.kind != Kind::Other)) library_->subscribe(i);
        return;
    }
    if (busy) {
        if (kit.button(tr("CANCEL"), {infoX, first}, button)) library_->cancel(open_);
        art.rect({infoX, first - 8}, {infoWide, 4}, MenuKit::cream(.15f));
        art.rect({infoX, first - 8}, {infoWide * std::min(1.f, float(e.done) / float(std::max<uint64_t>(1, i.size()))), 4}, MenuKit::green());
    } else if (older) {
        if (kit.button(tr("PLAY"), {infoX, first}, button, MenuKit::Look::Green, cannot.empty())) return local.play(e);
        if (kit.button(tr("UPDATE"), {infoX, first + kStep}, button)) library_->download(open_);
    } else if (!ready) {
        if (kit.button(e.hasNew ? tr("UPDATE") : tr("DOWNLOAD"), {infoX, first}, button, MenuKit::Look::Green)) library_->download(open_);
    } else if (kit.button(tr("PLAY"), {infoX, first}, button, MenuKit::Look::Green, cannot.empty())) return local.play(e);
    if (song && kit.lit(e.keep ? tr("KEPT: ITS VIDEO IS NEVER DELETED") : tr("KEEP ITS VIDEO"), {infoX, first + kStep * float(1 + older)}, button, e.keep)) library_->keep(open_, !e.keep);
    if (kit.button(tr("UNSUBSCRIBE"), {infoX, kBottom - 54}, button)) kit.ask("unsubscribe");
    if (kit.confirm("unsubscribe", tr("UNSUBSCRIBE"), song ? tr("Delete \"") + i.title + tr("\" from this computer? It can be downloaded again while its author publishes it.")
        : tr("Stop following \"") + i.title + tr("\"? The drill stays in its map, and is yours now."), tr("UNSUBSCRIBE"))) library_->unsubscribe(open_);
}

void WorkshopPage::links(MenuKit& kit, const Local& local) {
    const bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    if (kit.side(tr("ADD THIS LINK"), MenuKit::Look::Green, address_[0] != 0) || (enter && address_[0])) {
        linkNotice_ = library_->add(address_);
        if (linkNotice_.empty()) address_[0] = 0;
    }
    if (kit.side(view_.reading ? tr("READING...") : tr("REFRESH"), MenuKit::Look::Plain, !view_.reading)) library_->refresh();
    if (!linkNotice_.empty()) kit.sideText(tr(linkNotice_));
    kit.sideText(tr("Everything comes from GitHub, so who publishes does not see the address of your connection. Nobody checks what they publish. Only what you choose is downloaded."));
    kit.beginList("links", kTop);
    kit.section(tr("ADD A WORKSHOP"));
    kit.text(tr("Link"), address_, sizeof address_, "github.com/name/repository");
    kit.note(tr("Anybody can have a workshop, in a repository of GitHub, and a list can gather the ones of many people. Paste its link here."));
    if (local.opens >= 0) {
        bool on = local.opens == 1;
        if (kit.onOff(tr("Open the Links of Websites"), on, tr("The buttons \"Open in ValEngine\" of a website open the game and show what they are about. Nothing is downloaded until you choose it.")))
            local.opensLinks(on);
    }
    kit.section(tr("YOUR WORKSHOPS"));
    if (view_.sources.empty()) kit.note(tr("None yet."));
    for (const auto& s : view_.sources) {
        ImGui::PushID(s.address.c_str());
        std::string where = s.address.substr(s.address.find("://") + 3);
        if (const size_t end = where.find("/releases/latest/"); end != std::string::npos) where.resize(end);
        else if (where.ends_with("/workshop.json")) where.resize(where.size() - 14);
        const std::string detail = s.reading ? tr("reading...") : !s.error.empty() ? tr(s.error) : !s.asked ? "" : many(s.items, tr(s.items == 1 ? "thing" : "things"))
            + (s.recommended ? tr(", and ") + many(s.recommended, tr(s.recommended == 1 ? "more link" : "more links")) : "");
        if (kit.actions(kit.shortened(HudArt::Medium, 11.5f, s.name.empty() ? where : s.name + "  (" + where + ")", 560), detail, {tr("REMOVE")}) == 0) {
            leaves_ = s.address;
            kit.ask("leave");
        }
        ImGui::PopID();
    }
    kit.endList();
    if (kit.confirm("leave", tr("REMOVE THE LINK"), tr("What you chose from it stays on this computer, but is not updated any more."), tr("REMOVE"))) library_->leave(leaves_);
}

// What there is to publish, and what is in the folder already.
void WorkshopPage::gather(const Local& local) {
    if (!readMemory_) {
        readMemory_ = true;
        memory_ = workshop::remembered(local.memory);
        std::snprintf(page_, sizeof page_, "%s", view_.page.c_str());
    }
    if (const auto r = insides_.take()) {
        published_ = r->list;
        files_ = r->files;
        thingsAt_ = -9;
        if (!author_[0] && !published_.items.empty()) std::snprintf(author_, sizeof author_, "%s", published_.items.back().author.c_str());
    }
    if (!readPublished_ && !publishes_.runs() && !insides_.runs()) {
        readPublished_ = true;
        insides_.start([folder = local.folder] { return Inside{workshop::published(folder), workshop::filesOf(folder)}; });
    }
    if (ImGui::GetTime() - thingsAt_ < 2 || publishes_.runs() || insides_.runs()) return;
    thingsAt_ = ImGui::GetTime();
    things_.clear();
    std::set<std::string> taken;
    for (Thing& t : local.things()) {
        // what came from others is theirs to publish
        if (std::any_of(view_.entries.begin(), view_.entries.end(), [&](const Entry& e) { return !e.own && !e.drill.empty() && e.drill == t.file.filename().string(); })) continue;
        things_.push_back({std::move(t)});
    }
    // A file with another title is another thing: the name of one that was deleted is used again.
    const auto match = [&](Publishable& p, const std::string& id) {
        const auto i = std::find_if(published_.items.begin(), published_.items.end(), [&](const Item& o) { return o.id == id; });
        if (i != published_.items.end() && i->kind == p.thing.kind && taken.insert(id).second) p.id = id;
    };
    for (Publishable& p : things_)
        for (const auto& m : memory_.made)
            if (p.id.empty() && m.thing == p.thing.key && m.title == p.thing.title) match(p, m.id);
    for (Publishable& p : things_)
        for (const Item& i : published_.items)
            if (p.id.empty() && i.title == workshop::clean(p.thing.title, workshop::kLongestTitle)
                && std::none_of(memory_.made.begin(), memory_.made.end(), [&](const auto& m) { return m.id == i.id; }))
                match(p, i.id);
    for (Publishable& p : things_) {
        workshop::Draft d;
        d.kind = p.thing.kind;
        const Item* i = publishedOf(p.id);
        p.news = !i ? News::New : local.pack(p.thing, d).empty() && !workshop::isSame(local.folder, *i, d) ? News::Changed : News::None;
    }
    std::stable_sort(things_.begin(), things_.end(), [](const Publishable& a, const Publishable& b) { return a.news < b.news; });
    std::erase_if(picks_, [&](const std::string& k) { return std::none_of(things_.begin(), things_.end(), [&](const Publishable& p) { return p.thing.key == k; }); });
    if (picks_.empty()) fills_ = false;
}

const Item* WorkshopPage::publishedOf(const std::string& id) const {
    for (const Item& i : published_.items)
        if (!id.empty() && i.id == id) return &i;
    return nullptr;
}

std::vector<const WorkshopPage::Publishable*> WorkshopPage::picked() const {
    std::vector<const Publishable*> all;
    for (const Publishable& p : things_)
        if (picks_.contains(p.thing.key)) all.push_back(&p);
    return all;
}

// The form, with what the folder has of it when it is only one.
void WorkshopPage::fill(const Local& local) {
    const auto picks = picked();
    fills_ = true;
    if (filled_ == picks_) return;  // back to the same ones: what was written stays
    filled_ = picks_;
    chosen_.clear();
    readies_ = {};  // the pictures of another one may still be coming
    about_[0] = title_[0] = 0;
    if (picks.size() != 1) return;
    std::snprintf(title_, sizeof title_, "%s", workshop::clean(picks[0]->thing.title, sizeof title_ - 1).c_str());
    const Item* i = publishedOf(picks[0]->id);
    if (!i) return;
    std::snprintf(title_, sizeof title_, "%s", i->title.c_str());
    std::snprintf(author_, sizeof author_, "%s", i->author.c_str());
    std::snprintf(about_, sizeof about_, "%s", i->about.c_str());
    readies_.start([folder = local.folder, item = *i] {
        Ready r;
        for (auto& p : workshop::picturesOf(folder, item))
            if (auto seen = workshop::openPicture(p.reduced)) r.pictures.emplace_back(std::move(p), std::move(*seen));
        return r;
    });
}

// All of them in one go, one after the other: what goes wrong with one does not stop the others. quick: only what changed in the game.
void WorkshopPage::put(const Local& local, bool quick) {
    std::vector<std::pair<workshop::Draft, workshop::Memory::Made>> drafts;
    std::vector<std::pair<std::string, std::string>> wrong;  // what, and why
    const auto picks = picked();
    for (const Publishable* p : picks) {
        workshop::Draft d;
        d.kind = p->thing.kind;
        d.id = p->id;
        d.keeps = !p->id.empty() && (quick || picks.size() > 1);
        if (const std::string e = local.pack(p->thing, d); !e.empty()) {
            wrong.emplace_back(p->thing.title, e);
            continue;
        }
        d.title = workshop::clean(picks.size() == 1 ? title_ : p->thing.title, workshop::kLongestTitle);
        d.author = workshop::clean(author_, sizeof author_);
        d.about = workshop::clean(about_, sizeof about_, true);
        if (!d.keeps)
            for (const Chosen& c : chosen_) d.pictures.push_back(c.picture);
        drafts.emplace_back(std::move(d), workshop::Memory::Made{"", p->thing.key, p->thing.title});
    }
    copied_ = std::make_shared<std::atomic<int>>(0);
    copies_ = int(drafts.size());
    publishes_.start([folder = local.folder, file = local.memory, memory = memory_, drafts = std::move(drafts), wrong = std::move(wrong), copied = copied_] {
        Done r{memory, 0, wrong};
        for (auto [draft, made] : drafts) {
            const auto p = workshop::publish(folder, draft);
            ++*copied;
            if (!p.error.empty()) {
                r.wrong.emplace_back(made.title, p.error);
                continue;
            }
            r.good++;
            made.id = p.id;
            std::erase_if(r.memory.made, [&](const auto& m) { return m.id == made.id || m.thing == made.thing; });
            r.memory.made.push_back(made);
        }
        workshop::remember(file, r.memory);
        return r;
    });
}

void WorkshopPage::publish(MenuKit& kit, const Local& local) {
    gather(local);
    if (fills_) details(kit, local);
    else choosing(kit, local);
}

// What to publish, and what is left to do with the folder.
void WorkshopPage::choosing(MenuKit& kit, const Local& local) {
    const bool copies = publishes_.runs(), busy = copies || insides_.runs();
    const auto picks = picked();
    const bool updates = !picks.empty() && std::all_of(picks.begin(), picks.end(), [](const Publishable* p) { return !p->id.empty(); });
    const std::string count = picks.size() > 1 ? " " + std::to_string(picks.size()) : "";
    if (copies) kit.side((tr("COPYING ") + std::to_string(std::min(copies_, *copied_ + 1)) + tr(" OF ") + std::to_string(copies_)).c_str(), MenuKit::Look::Green, false);
    else if (updates) {
        if (kit.side((tr("UPDATE") + count).c_str(), MenuKit::Look::Green, !busy)) put(local, true);
        if (picks.size() == 1 && kit.side(tr("CHANGE ITS DETAILS"), MenuKit::Look::Plain, !busy)) fill(local);
    } else if (kit.side((tr("CONTINUE") + count).c_str(), MenuKit::Look::Green, !busy && !picks.empty())) fill(local);

    const auto sends = workshop::differences(files_, memory_.online);
    std::vector<std::string> leaves;
    for (const auto& [name, sha] : memory_.online)
        if (!files_.contains(name)) leaves.push_back(name);
    const std::string list = workshop::addressOf(page_);
    const size_t cut = list.find("/releases/latest/");
    const bool knows = cut != std::string::npos, isOnline = !memory_.online.empty();
    if (kit.side(tr("OPEN THE FOLDER"), MenuKit::Look::Plain, !published_.items.empty())) local.explorer(local.folder, sends);
    if (kit.side(!knows ? tr("CREATE A REPOSITORY") : isOnline ? tr("OPEN THE RELEASE") : tr("NEW RELEASE ON GITHUB"))) {
        if (knows) library_->page(page_);
        local.browser(!knows ? "https://github.com/new" : list.substr(0, cut) + (isOnline ? "/releases/latest" : "/releases/new?tag=v1&title=Workshop"));
    }
    if (!publishNotice_.empty()) kit.sideText(publishNotice_);
    kit.sideText(tr("The game sends nothing by itself: you choose where the folder goes."));

    kit.beginList("publish", kTop);
    if (!busy && (!sends.empty() || !leaves.empty()) && !published_.items.empty()) {
        kit.section(tr("TO PUT ONLINE"));
        const auto names = [](const std::vector<std::string>& all) {
            std::string s;
            for (size_t k = 0; k < all.size() && k < 8; k++) s += (k ? ", " : "") + all[k];
            return s + (all.size() > 8 ? tr(" and ") + std::to_string(all.size() - 8) + tr(" more") : "");
        };
        if (!sends.empty()) kit.note(many(sends.size(), tr(sends.size() == 1 ? "file" : "files")) + ": " + names(sends) + ".");
        if (isOnline && !leaves.empty()) kit.note(tr("Not needed there any more: ") + names(leaves) + ".");
        kit.note(isOnline ? tr("Edit your latest release, delete from it the files with these names, and drop the new ones. OPEN THE FOLDER has them selected.")
            : tr("Make a release in your repository, with a tag such as v1, and drop all of them. OPEN THE FOLDER has them selected."));
        if (kit.actions(tr("When you are done, the game will only ask for what changes"), "", {tr("IT IS DONE")}) == 0) {
            memory_.online = files_;
            publishNotice_ = workshop::remember(local.memory, memory_) ? "" : tr("It could not be saved.");
        }
    }
    kit.section(tr("CHOOSE WHAT TO PUBLISH"));
    if (things_.empty()) kit.note(thingsAt_ < 0 ? tr("Reading...") : tr("There is nothing to publish yet. Make a drill on a map, and it shows up here."));
    else {
        kit.enabled(!busy);
        const int all = kit.buttons({tr("ALL"), tr("NEW AND CHANGED"), tr("NONE")});
        if (all >= 0) {
            picks_.clear();
            for (const Publishable& p : things_)
                if (all == 0 || (all == 1 && p.news != News::None)) picks_.insert(p.thing.key);
        }
        for (const Publishable& p : things_) {
            bool on = picks_.contains(p.thing.key);
            ImGui::PushID(p.thing.key.c_str());
            if (kit.pick(p.thing.label, p.news == News::New ? tr("new") : p.news == News::Changed ? tr("changed since you published it") : tr("published"), on)) {
                if (on) picks_.insert(p.thing.key);
                else picks_.erase(p.thing.key);
                publishNotice_.clear();
            }
            ImGui::PopID();
        }
        kit.enabled(true);
    }
    kit.section(tr("YOUR REPOSITORY"));
    kit.text(tr("Link"), page_, sizeof page_, "github.com/name/repository");
    if (kit.settled() && knows) library_->page(page_);
    kit.note(tr("It is free: a public repository of GitHub with a README, since an empty one cannot have releases, and in it a release with every file of the folder. This link is your workshop, whatever you add to it later."));
    kit.section(tr("IN THE FOLDER"));
    if (published_.items.empty()) kit.note(tr("Nothing yet."));
    for (const Item& i : published_.items) {
        ImGui::PushID(i.id.c_str());
        if (kit.actions(i.title, about(local, i), {tr("REMOVE")}, busy ? 1 : 0) == 0) {
            removes_ = i.id;
            kit.ask("unpublish");
        }
        ImGui::PopID();
    }
    kit.endList();
    if (kit.confirm("unpublish", tr("REMOVE FROM THE FOLDER"), tr("Yours stays in the game. Who already has your link stops seeing it when you put the new list online."), tr("REMOVE"))) {
        publishNotice_ = tr(workshop::unpublish(local.folder, removes_));
        readPublished_ = false;
    }
}

void WorkshopPage::details(MenuKit& kit, const Local& local) {
    HudArt& art = kit.art;
    const auto picks = picked();
    const size_t news = size_t(std::count_if(picks.begin(), picks.end(), [](const Publishable* p) { return p->id.empty(); }));
    const bool one = picks.size() == 1;
    const bool hasName = !one || !workshop::clean(title_, sizeof title_).empty();
    if (kit.side(one ? tr("PUT IN THE FOLDER") : (tr("PUT ") + std::to_string(picks.size()) + tr(" IN THE FOLDER")).c_str(), MenuKit::Look::Green, !readies_.runs() && (!withSongs || !chosen_.empty()) && hasName)) {
        put(local, false);
        fills_ = false;
        return;
    }
    if (withSongs && kit.side(tr("ADD PICTURES"), MenuKit::Look::Plain, !readies_.runs() && chosen_.size() < workshop::kMostPictures)) {
        if (local.pictures.empty()) picker_.openPictures(local.window);
        else addPictures(local.pictures);
    }
    if (kit.side(tr("BACK"))) fills_ = false;
    if (readies_.runs()) kit.sideText(tr("Reading the pictures..."));
    else if (!publishNotice_.empty()) kit.sideText(publishNotice_);

    constexpr float kPictures = 620;
    kit.beginList("details", kTop, kPictures - 16);
    kit.section(one ? tr("DETAILS") : (tr("DETAILS OF ") + std::to_string(news) + tr(" NEW")).c_str());
    if (one) kit.text(tr("Name"), title_, sizeof title_);
    else {
        std::string names;
        for (const Publishable* p : picks)
            if (p->id.empty()) names += (names.empty() ? "" : ", ") + p->thing.title;
        kit.note(tr("Each one keeps its name: ") + names + tr(". The author and the description are the same for all of them, and you can change the ones of each later."));
        if (news < picks.size()) kit.note(many(picks.size() - news, tr(picks.size() - news == 1 ? "other" : "others")) + tr(" only get the new version: the details they have stay."));
    }
    kit.text(tr("Author"), author_, sizeof author_, tr("How you want to be called"));
    kit.writing(tr("Description"), about_, sizeof about_, 150);
    kit.endList();

    if (!withSongs) return;
    art.text(HudArt::Title, 25, {kListX, kPictures}, tr("PICTURES"), MenuKit::cream());
    const float wide = kit.width() - kSide - kListX, across = (wide - 12 * 5) / 6, tall = across * 9 / 16;
    kit.paragraph(HudArt::Regular, 11, {kListX, kPictures + 46}, wide, chosen_.empty() ? tr("Add at least one. The first is the cover, and the others are seen when somebody opens it.")
        : tr("The first is the cover. Click another one to put it first."), MenuKit::cream(.6f));
    int first = -1, leaves = -1;
    for (size_t k = 0; k < chosen_.size(); k++) {
        const ImVec2 size{across, tall}, at{kListX + (across + 12) * float(k), kPictures + 84};
        ImGui::PushID(int(k));
        // before the picture, which is under it
        ImGui::SetNextItemAllowOverlap();
        if (kit.zone("picture", at, size)) first = int(k);
        const float light = .75f + .25f * kit.warm();
        art.rect(at, size, MenuKit::dark());
        art.cover(&chosen_[k].image, at, size, {light, light, light});
        kit.border(at, size, k ? MenuKit::cream(.3f) : MenuKit::green());
        if (!k) {
            art.rect({at.x, at.y + tall - 26}, {70, 26}, MenuKit::green());
            kit.middle(HudArt::Medium, 9, {at.x + 35, at.y + tall - 13}, tr("COVER"), MenuKit::dark());
        }
        art.rect({at.x + across - 34, at.y}, {34, 34}, MenuKit::dark(.8f));
        if (kit.button("X", {at.x + across - 34, at.y}, {34, 34})) leaves = int(k);
        ImGui::PopID();
    }
    if (leaves >= 0) chosen_.erase(chosen_.begin() + leaves);
    else if (first > 0) std::rotate(chosen_.begin(), chosen_.begin() + first, chosen_.begin() + first + 1);
}
