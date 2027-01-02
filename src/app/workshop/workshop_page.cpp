#include "app/workshop/workshop_page.h"
#include "app/workshop/drill_picture.h"
#include "game/drills/drill_code.h"
#include "game/ui/language.h"
#include <algorithm>
#include <iterator>

using workshop::Item;
using Entry = workshop::Library::Entry;

namespace {
    constexpr float kSide = 76, kListX = 476, kTop = MenuKit::kUnderSubtabs, kBottom = MenuKit::kBottom;

    std::string many(size_t n, const std::string& what) { return std::to_string(n) + ' ' + what; }
    bool has(const std::string& text, const std::string& word) { return upperCase(text).find(upperCase(word)) != std::string::npos; }

    std::string whereOf(const WorkshopPage::Local& local, const std::string& map, bool defense) {
        const auto i = std::find_if(local.maps.begin(), local.maps.end(), [&](const auto& m) { return m.first == map; });
        return (i == local.maps.end() ? upperCase(map) : i->second) + ", " + (defense ? tr("DEFENSE") : tr("ATTACK"));
    }
    std::string places(const Item& i) {
        return ", " + many(size_t(i.parts), i.defense ? tr(i.parts == 1 ? "path" : "paths") : tr(i.parts == 1 ? "place" : "places"));
    }
}

const Entry* WorkshopPage::entryOf(const std::string& id) const {
    const auto i = std::find_if(view_.entries.begin(), view_.entries.end(), [&](const Entry& e) { return e.item.id == id; });
    return i == view_.entries.end() ? nullptr : &*i;
}

// As the list has it now; or, when it is not there any more, as it was chosen.
const Item* WorkshopPage::itemOf(const std::string& id) const {
    for (const Item& i : view_.items)
        if (i.id == id) return &i;
    const Entry* e = entryOf(id);
    return e ? &e->item : nullptr;
}

void WorkshopPage::draw(MenuKit& kit, const Local& local, int& sub) {
    sub = std::clamp(sub, 0, int(Publish));
    if (!asked_) {
        asked_ = true;
        library_->refresh();
    }
    if (const unsigned now = library_->revision(); now != seen_) {
        seen_ = now;
        view_ = library_->view();
        plans_.clear();
    }
    photos_->step();
    if (!open_.empty() && !itemOf(open_)) open_.clear();
    if (!open_.empty()) return detail(kit, local);
    kit.subtabs({tr("BROWSE"), tr("SUBSCRIBED"), tr("PUBLISH")}, sub);
    if (sub == Publish) publish(kit, local);
    else if (sub == Followed) followed(kit, local);
    else browse(kit, local);
}

void WorkshopPage::refreshes(MenuKit& kit) {
    if (kit.side(view_.reading ? tr("READING...") : tr("REFRESH"), MenuKit::Look::Plain, !view_.reading)) library_->refresh();
    if (!view_.error.empty()) kit.sideText(tr(view_.error));
    else if (!view_.reading && view_.asked) kit.sideText(tr("Read at ") + view_.readAt + ". " + tr("A drill that was just shared can take some 5 minutes to show here, even with REFRESH."));
}

void WorkshopPage::browse(MenuKit& kit, const Local& local) {
    kit.sideSearch(words_, sizeof words_);
    const ImVec2 size{396, 46};
    std::vector<std::string> maps{tr("EVERY MAP")};
    for (const auto& [file, name] : local.maps) maps.push_back(name);
    kit.choice("map", {44, 242}, size, map_, maps);
    kit.choice("side", {44, 296}, size, side_, {tr("ATTACK AND DEFENSE"), tr("ATTACK"), tr("DEFENSE")});
    kit.choice("order", {44, 350}, size, order_, {tr("TRENDING"), tr("MOST VOTED"), tr("NEWEST"), tr("BY NAME")});
    kit.sideGap(174);
    refreshes(kit);

    const std::string map = map_ > 0 && map_ <= int(local.maps.size()) ? local.maps[size_t(map_ - 1)].first : "";
    const std::string words = workshop::clean(words_, sizeof words_);
    std::vector<const Item*> items;
    for (const Item& i : view_.items) {
        if ((!map.empty() && i.map != map) || (side_ && i.defense != (side_ == 2))) continue;
        if (!words.empty() && !has(i.title, words) && !has(i.author, words) && !has(i.about, words)) continue;
        items.push_back(&i);
    }
    workshop::sortBy(workshop::Order(order_), items);
    size_t best = 0;
    if (order_ == 0 && words.empty())
        while (best < std::min<size_t>(3, items.size()) && items[best]->week > 0) best++;
    cards(kit, local, items, !view_.asked || (view_.reading && view_.items.empty()) ? tr("Reading the list...") : !view_.items.empty() ? tr("Nothing is like this.")
        : view_.error.empty() ? tr("Nobody shared a drill yet. Yours can be the first, in PUBLISH.") : "", best);
}

void WorkshopPage::followed(MenuKit& kit, const Local& local) {
    int updates = view_.updates ? 0 : 1;
    if (kit.choice("updates", {44, kTop}, {396, 46}, updates, {tr("UPDATES BY ITSELF"), tr("ASKS BEFORE UPDATING")})) library_->updates(updates == 0);
    std::vector<const Item*> items;
    for (const Entry& e : view_.entries) items.push_back(itemOf(e.item.id));
    cards(kit, local, items, tr("You are not subscribed to anything yet. What you choose in BROWSE goes with your drills, and its new versions show here."));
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
    size_t shown = 0, after = 0;
    for (size_t k = 0; k < items.size(); k++) {
        const int n = int(k) - int(large);
        const ImVec2 at = k < large ? ImVec2{kListX + (acrossLarge + kGap) * float(k), kit.areaTop()}
            : ImVec2{kListX + (across + kGap) * float(n % columns), kit.areaTop() + under + (tall + kGap) * float(n / columns)};
        const ImVec2 size = k < large ? ImVec2{acrossLarge, tallLarge} : ImVec2{across, tall};
        if (!kit.shows(at.y, size.y)) continue;
        card(kit, local, *items[k], at, size, k < best ? int(k) + 1 : 0);
        shown++, after = k + 1;
    }
    // the photos of what comes next in the list are ready when it is reached; the rest of it has none until then
    std::vector<std::pair<std::string, std::string>> next;
    for (size_t k = after; k < std::min(items.size(), after + shown); k++) next.emplace_back(items[k]->code, items[k]->map);
    photos_->others(std::move(next));
    if (items.empty()) kit.paragraph(HudArt::Regular, 11.5f, {kListX, kit.areaTop() + 4}, wide, none, MenuKit::cream(.65f));
    kit.endArea(under + (tall + kGap) * float((int(items.size() - large) + columns - 1) / columns));
}

const DrillPlan& WorkshopPage::planOf(const Item& i) {
    const auto [plan, isNew] = plans_.try_emplace(i.code);
    std::string why;
    if (isNew) readDrillCode(i.code, plan->second, why);
    return plan->second;
}

bool WorkshopPage::photo(MenuKit& kit, const Item& i, ImVec2 at, ImVec2 size, float light, float zoom) {
    const HudImage* const taken = photos_->of(i.code, i.map);
    kit.art.cover(taken ? taken : kit.art.find("mode:" + i.map), at, size, {light, light, light}, zoom);
    return taken;
}

void WorkshopPage::card(MenuKit& kit, const Local& local, const Item& i, ImVec2 at, ImVec2 size, int place) {
    HudArt& art = kit.art;
    ImGui::PushID(i.id.c_str());
    if (kit.zone("card", at, size)) open_ = i.id;
    ImGui::PopID();
    const float w = kit.warm(), light = .8f + .2f * w, high = size.x * 9 / 16;
    art.rect(at, size, MenuKit::dark(.9f));
    if (photo(kit, i, at, {size.x, high}, light, 1 + .04f * w)) {
        // the minimap in a corner of it
        const ImVec2 tiny{size.x * .36f, high * .46f}, corner{at.x + size.x - tiny.x - 10, at.y + high - tiny.y - 10};
        if (drawDrillPicture(art, planOf(i), corner, tiny)) kit.border(corner, tiny, MenuKit::cream(.5f));
    } else drawDrillPicture(art, planOf(i), at, {size.x, high}, light);
    if (place) {
        const std::string text = "#" + std::to_string(place) + tr(" THIS WEEK");
        const float wide = art.measure(HudArt::Medium, 9, text).x + 20;
        art.rect(at, {wide, 26}, MenuKit::green());
        kit.middle(HudArt::Medium, 9, {at.x + wide / 2, at.y + 13}, text, MenuKit::dark());
    }
    if (const Entry* e = entryOf(i.id)) {
        const bool edited = !e->hasNew && local.edited(*e);
        const std::string state = e->hasNew ? tr("NEW VERSION") : edited ? tr("EDITED") : tr("SUBSCRIBED");
        const float wide = art.measure(HudArt::Medium, 9, state).x + 20;
        art.rect({at.x, at.y + high - 26}, {wide, 26}, edited ? MenuKit::amber() : MenuKit::green());
        kit.middle(HudArt::Medium, 9, {at.x + wide / 2, at.y + high - 13}, state, MenuKit::dark());
    }
    art.text(HudArt::Medium, 12, {at.x + 14, at.y + high + 10}, kit.shortened(HudArt::Medium, 12, i.title, size.x - 28), MenuKit::cream());
    art.text(HudArt::Regular, 9.5f, {at.x + 14, at.y + high + 34}, kit.shortened(HudArt::Regular, 9.5f, whereOf(local, i.map, i.defense) + places(i), size.x - 28), MenuKit::cream(.7f));
    float room = size.x - 28;
    if (!i.page.empty()) {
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
    const DrillPlan& plan = planOf(i);
    constexpr float kTopY = 128, kGap = 14, kFacts = 78, kAbout = 96, kTallest = kBottom - kTopY - kFacts - kAbout - 2 * kGap;
    const float all = kit.width() - 2 * kSide, wide = std::min(all * .62f, kTallest * 16 / 9), infoX = kSide + wide + 36, infoWide = all - wide - 36;

    // on the left, where it is, how it is played and what its author says
    const ImVec2 at{kSide, kTopY}, size{wide, wide * 9 / 16};
    art.rect(at, size, MenuKit::dark(.85f));
    photo(kit, i, at, size);
    kit.border(at, size, MenuKit::cream(.25f));
    const auto [least, most] = plan.bots();
    const std::pair<std::string, std::string> facts[]{
        {tr(i.defense ? "PATHS" : "PLACES"), std::to_string(i.parts)},
        {tr("BOTS"), i.defense ? std::to_string(plan.atOnce) + tr(" at a time") : least == most ? std::to_string(least) : std::to_string(least) + " - " + std::to_string(most)},
        {tr("TIME"), plan.seconds ? std::to_string(plan.seconds) + " s" : tr("No limit")},
        {tr("SPIKE"), plan.spike ? tr("Planted") : tr("None")}};
    float y = kTopY + size.y + kGap;
    const float across = (wide - kGap * 3) / 4;
    for (size_t k = 0; k < std::size(facts); k++) {
        const float x = kSide + (across + kGap) * float(k);
        art.rect({x, y}, {across, kFacts}, MenuKit::dark(.8f));
        art.rect({x, y}, {3, kFacts}, MenuKit::green(.8f));
        art.text(HudArt::Medium, 9, {x + 18, y + 14}, kit.shortened(HudArt::Medium, 9, facts[k].first, across - 28), MenuKit::cream(.55f));
        art.text(HudArt::Medium, 15, {x + 18, y + 36}, kit.shortened(HudArt::Medium, 15, facts[k].second, across - 28), MenuKit::cream());
    }
    y += kFacts + kGap;
    kit.beginArea("about", {kSide, y}, {wide, kBottom - y});
    kit.endArea(kit.paragraph(HudArt::Regular, 11.5f, {kSide, kit.areaTop()}, wide - 8, i.about.empty() ? tr("No description.") : i.about, MenuKit::cream(i.about.empty() ? .5f : .85f)) + 4);

    // on the right, its minimap as tall as the photo, what it is, and at the bottom what can be done with it
    constexpr float kTitle = 22, kPlay = 50, kOther = 44, kBetween = 8;
    const ImVec2 map{infoWide, kTallest};
    if (drawDrillPicture(art, plan, {infoX, kTopY}, map)) {
        const float line = kTopY + map.y - 34;
        art.rect({infoX, line}, {infoWide, 34}, MenuKit::dark(.75f));
        float x = infoX + 14;
        const std::pair<std::string, HudColor> marks[]{{tr("START"), MenuKit::green()}, {tr("BOTS"), MenuKit::red()}};
        for (const auto& [name, color] : marks) {
            art.diamond({x + 6, line + 17}, 6, color, true);
            art.text(HudArt::Medium, 9.5f, {x + 20, line + 9}, name, MenuKit::cream(.8f));
            x += art.measure(HudArt::Medium, 9.5f, name).x + 48;
        }
    } else art.cover(art.find("mode:" + i.map), {infoX, kTopY}, map);
    kit.border({infoX, kTopY}, map, MenuKit::cream(.25f));

    y = kTopY + map.y + kGap;
    const float title = kTitle * std::clamp(infoWide / std::max(art.measure(HudArt::Title, kTitle, i.title).x, 1.f), .7f, 1.f);  // a long name is smaller, in the same line
    art.text(HudArt::Title, title, {infoX, y - 4}, kit.shortened(HudArt::Title, title, i.title, infoWide), MenuKit::cream());
    const std::string where = whereOf(local, i.map, i.defense), by = i.author.empty() ? "" : std::string("   ") + tr("by ") + i.author;
    const float whereWide = art.measure(HudArt::Medium, 11, where).x;
    art.text(HudArt::Medium, 11, {infoX, y + 36}, where, MenuKit::green());
    art.text(HudArt::Regular, 11, {infoX + whereWide, y + 36}, kit.shortened(HudArt::Regular, 11, by, infoWide - whereWide), MenuKit::cream(.7f));
    const std::string cannot = found ? local.plays(*found) : "";
    std::string told = found && found->hasNew ? tr("Its author published another version.") : cannot.empty() && found && local.edited(*found) ? tr("You changed it: it is not the version you subscribed to anymore.") : cannot;
    if (const int votes = i.votes + i.against; told.empty() && !i.page.empty())
        told = !votes ? tr("NOBODY VOTED YET") : std::to_string((100 * i.votes + votes / 2) / votes) + tr("% LIKE IT, ") + std::to_string(votes) + (votes == 1 ? tr(" VOTE") : tr(" VOTES"))
            + (i.week ? ", " + std::to_string(i.week) + tr(" THIS WEEK") : "");
    art.text(HudArt::Regular, 10.5f, {infoX, y + 58}, kit.shortened(HudArt::Regular, 10.5f, told, infoWide), MenuKit::cream(.7f));

    const float second = kBottom - kOther, first = second - kBetween - kPlay, halfWide = (infoWide - kBetween) / 2, right = infoX + halfWide + kBetween;
    if (!found) {
        if (kit.button(tr("SUBSCRIBE"), {infoX, first}, {infoWide, kPlay}, MenuKit::Look::Green)) library_->subscribe(i);
    } else {
        if (kit.button(tr("PLAY"), {infoX, first}, {found->hasNew ? halfWide : infoWide, kPlay}, MenuKit::Look::Green, cannot.empty())) return local.play(*found);
        if (found->hasNew && kit.button(tr("UPDATE"), {right, first}, {halfWide, kPlay})) library_->update(open_);
        if (kit.button(tr("UNSUBSCRIBE"), {infoX, second}, {i.page.empty() ? infoWide : halfWide, kOther})) kit.ask("unsubscribe");
    }
    if (!i.page.empty() && kit.button(tr("VOTE"), {found ? right : infoX, second}, {found ? halfWide : infoWide, kOther})) kit.ask("vote");
    if (kit.confirm("unsubscribe", tr("UNSUBSCRIBE"), tr("Stop following \"") + i.title + tr("\"? The drill stays in its map, and is yours now."), tr("UNSUBSCRIBE"))) library_->unsubscribe(open_);
    if (kit.confirm("vote", tr("VOTE"), tr("Your browser opens its page in GitHub. Put a thumb up or down under the text, with your account, which is free: one vote for each. It counts here in about an hour."), tr("OPEN THE PAGE"))) local.browser(i.page);
}

// The drills of the player. Sharing one opens its page already filled in, and what is in the list with the same code is shared already.
void WorkshopPage::publish(MenuKit& kit, const Local& local) {
    if (ImGui::GetTime() - mineAt_ > 2) {
        mineAt_ = ImGui::GetTime();
        mine_ = local.drills();
        // what came from others is theirs to share
        std::erase_if(mine_, [&](const Mine& m) {
            return std::any_of(view_.entries.begin(), view_.entries.end(), [&](const Entry& e) { return !e.own && e.drill == m.file; });
        });
    }
    refreshes(kit);
    if (!notice_.empty()) kit.sideText(notice_);
    kit.sideText(tr("It needs a GitHub account, which is free, and your name there is shown as the author. Nothing is sent before you confirm it in the browser."));

    kit.beginList("publish", kTop);
    kit.section(tr("YOUR DRILLS"));
    kit.note(tr("PUBLISH opens a page in your browser that is already filled in: press Create there, and everybody sees the drill here in a few minutes. Publishing again with the same name updates it."));
    if (mine_.empty()) kit.note(tr("There is nothing to publish yet. Make a drill on a map, and it shows up here."));
    for (const Mine& m : mine_) {
        const auto shared = std::find_if(view_.items.begin(), view_.items.end(), [&](const Item& i) { return i.code == m.code; });
        const bool isShared = shared != view_.items.end();
        const auto opened = sent_.find(m.file);
        const bool isSent = !isShared && opened != sent_.end() && opened->second == m.code;
        ImGui::PushID(m.file.c_str());
        const std::string where = whereOf(local, m.map, m.defense);
        const auto opens = [&] {
            const auto share = workshop::shareLink(m.title, m.code);
            if (!share.whole) local.copies(m.code);
            local.browser(share.link);
            sent_[m.file] = m.code;
            notice_ = share.whole ? tr("Press Create in the page that opened in your browser.")
                : tr("This drill is large, so its code was copied: press Ctrl+V in the field of the code, in the page that opened, and then Create.");
        };
        if (kit.actions(m.title, isShared ? where + ", " + tr("published") : isSent ? where + ", " + tr("waiting for the list") : where,
                {isShared ? tr("OPEN THE PAGE") : isSent ? tr("OPEN AGAIN") : tr("PUBLISH")}, isShared && shared->page.empty() ? 1 : 0) == 0) {
            if (isShared) local.browser(shared->page);
            else if (isSent) kit.ask("again");
            else opens();
        }
        if (isSent && kit.confirm("again", tr("OPEN AGAIN"), tr("You already opened the page of this drill. If you pressed Create there, it is on its way, and shows here in some minutes. Open it again only if you closed it before that."), tr("OPEN AGAIN"))) opens();
        ImGui::PopID();
    }
    kit.endList();
}
