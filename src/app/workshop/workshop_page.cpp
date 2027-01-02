#include "app/workshop/workshop_page.h"
#include "app/workshop/drill_picture.h"
#include "game/drills/drill_code.h"
#include "game/ui/language.h"
#include <algorithm>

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

// Of the drill itself. While the minimaps were not read from the game, the one of its map.
void WorkshopPage::picture(MenuKit& kit, const Item& i, ImVec2 at, ImVec2 size, float light, float zoom) {
    const auto [plan, isNew] = plans_.try_emplace(i.code);
    std::string why;
    if (isNew) readDrillCode(i.code, plan->second, why);
    if (!drawDrillPicture(kit.art, plan->second, at, size, light)) kit.art.cover(kit.art.find("mode:" + i.map), at, size, {light, light, light}, zoom);
}

void WorkshopPage::card(MenuKit& kit, const Local& local, const Item& i, ImVec2 at, ImVec2 size, int place) {
    HudArt& art = kit.art;
    ImGui::PushID(i.id.c_str());
    if (kit.zone("card", at, size)) open_ = i.id;
    ImGui::PopID();
    const float w = kit.warm(), light = .8f + .2f * w, high = size.x * 9 / 16;
    art.rect(at, size, MenuKit::dark(.9f));
    picture(kit, i, at, {size.x, high}, light, 1 + .04f * w);
    if (place) {
        const std::string text = "#" + std::to_string(place) + tr(" THIS WEEK");
        const float wide = art.measure(HudArt::Medium, 9, text).x + 20;
        art.rect(at, {wide, 26}, MenuKit::green());
        kit.middle(HudArt::Medium, 9, {at.x + wide / 2, at.y + 13}, text, MenuKit::dark());
    }
    if (const Entry* e = entryOf(i.id)) {
        const std::string state = e->hasNew ? tr("NEW VERSION") : tr("SUBSCRIBED");
        const float wide = art.measure(HudArt::Medium, 9, state).x + 20;
        art.rect({at.x, at.y + high - 26}, {wide, 26}, MenuKit::green());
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
    constexpr float kTopY = 128, kGap = 24, kStep = 62;
    const float all = kit.width() - 2 * kSide, wide = all * .64f, infoX = kSide + wide + 36, infoWide = all - wide - 36;
    const ImVec2 at{kSide, kTopY}, size{wide, kBottom - kTopY};
    art.rect(at, size, MenuKit::dark(.85f));
    picture(kit, i, at, size, 1, 1);
    kit.border(at, size, MenuKit::cream(.25f));

    float y = kTopY;
    y += kit.paragraph(HudArt::Title, 27, {infoX, y}, infoWide, i.title, MenuKit::cream()) + 8;
    art.text(HudArt::Medium, 11, {infoX, y}, kit.shortened(HudArt::Medium, 11, whereOf(local, i.map, i.defense) + places(i), infoWide), MenuKit::green());
    y += 26;
    if (!i.author.empty()) art.text(HudArt::Regular, 11, {infoX, y}, tr("by ") + i.author, MenuKit::cream(.6f));
    if (const int votes = i.votes + i.against; !i.page.empty()) {
        y += 26;
        art.text(HudArt::Medium, 11, {infoX, y}, !votes ? tr("NOBODY VOTED YET") : std::to_string((100 * i.votes + votes / 2) / votes) + tr("% LIKE IT, ") + std::to_string(votes) + (votes == 1 ? tr(" VOTE") : tr(" VOTES"))
            + (i.week ? ", " + std::to_string(i.week) + tr(" THIS WEEK") : ""), MenuKit::cream(.85f));
    }
    y += 38;

    const std::string cannot = found ? local.plays(*found) : "", told = found && found->hasNew ? tr("Its author published another version.") : cannot;
    const int rows = (found ? 2 + found->hasNew : 1) + !i.page.empty();
    const float first = kBottom - 54 - kStep * float(rows - 1), notice = first - 70;
    kit.beginArea("about", {infoX, y}, {infoWide, notice - y - kGap / 2});
    kit.endArea(kit.paragraph(HudArt::Regular, 11.5f, {infoX, kit.areaTop()}, infoWide - 8, i.about.empty() ? tr("No description.") : i.about, MenuKit::cream(.85f)) + 4);
    if (!told.empty()) kit.paragraph(HudArt::Regular, 11, {infoX, notice}, infoWide, told, MenuKit::cream(.8f));

    const ImVec2 button{infoWide, 54};
    if (!i.page.empty()) {
        if (kit.button(tr("VOTE"), {infoX, kBottom - 54 - (found ? kStep : 0)}, button)) kit.ask("vote");
        if (kit.confirm("vote", tr("VOTE"), tr("Your browser opens its page in GitHub. Put a thumb up or down under the text, with your account, which is free: one vote for each. It counts here in about an hour."), tr("OPEN THE PAGE"))) local.browser(i.page);
    }
    if (!found) {
        if (kit.button(tr("SUBSCRIBE"), {infoX, first}, button, MenuKit::Look::Green)) library_->subscribe(i);
        return;
    }
    if (kit.button(tr("PLAY"), {infoX, first}, button, MenuKit::Look::Green, cannot.empty())) return local.play(*found);
    if (found->hasNew && kit.button(tr("UPDATE"), {infoX, first + kStep}, button)) library_->update(open_);
    if (kit.button(tr("UNSUBSCRIBE"), {infoX, kBottom - 54}, button)) kit.ask("unsubscribe");
    if (kit.confirm("unsubscribe", tr("UNSUBSCRIBE"), tr("Stop following \"") + i.title + tr("\"? The drill stays in its map, and is yours now."), tr("UNSUBSCRIBE"))) library_->unsubscribe(open_);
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
