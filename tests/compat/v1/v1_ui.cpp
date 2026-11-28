// Frozen 1.x compatibility check (spec 034 FR-12; README.md): UI widgets (spec 028) and localization (spec
// 029), written against docs/api/ui.md and localization.md. Compiled, never run.

#include <nnh/events.hpp>
#include <nnh/gfx.hpp>
#include <nnh/localization.hpp>
#include <nnh/scene.hpp>
#include <nnh/ui.hpp>
#include <utility>

namespace compat_v1 {

enum class Item { NewGame, Sound, Quit };

const nnh::loc::UiFontRole kRoles[] = {{0, "body"}, {1, "title"}};

class Menu : public nnh::Scene {
  public:
    Menu() {
        auto made = nnh::Ui::create({.widgets = 16});
        if (!made) return;
        ui_ = std::move(made.value());
        const nnh::UiWidget menu =
            ui_.vbox(ui_.root(nnh::Screen::Bottom),
                     {.layout = {.width = 160, .place = {.anchor = nnh::UiAnchor::Center}}});
        ui_.label(menu, {.text = "Title", .wrap = true});
        ui_.button(menu, {.text = "New game", .key = Item::NewGame});
        ui_.toggle(menu, {.text = "Sound", .checked = true, .key = Item::Sound});
        ui_.button(menu, {.text = "Quit", .key = Item::Quit});
        ui_.bind(*this);
    }
    void on_enter() override {
        nnh::loc::apply(ui_, kRoles);
        language_ = nnh::events::subscribe<&Menu::on_language>(this);
    }
    void on_language(const nnh::LanguageChanged&) { nnh::loc::apply(ui_, kRoles); }
    void update() override {
        if (ui_.activated(Item::Quit)) nnh::scenes::pop();
    }
    void draw() override { ui_.draw(); }

  private:
    nnh::Ui ui_;
    nnh::Subscription language_;
};

bool localize(int coins) {
    if (!nnh::loc::start({.language = "en"})) return false;
    nnh::gfx::draw_text(nnh::Screen::Top, {8, 8}, nnh::loc::tr("menu.new_game"),
                        {.font = nnh::loc::font("body")});
    char line[64];
    nnh::loc::format(line, sizeof line, "shop.items", nnh::loc::arg("count", coins));
    (void)nnh::loc::set_language("ja");
    nnh::loc::stop();
    return true;
}

} // namespace compat_v1
