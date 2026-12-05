#include "sim.hpp"

namespace wd {
namespace {
using A=Action;
using N=Need;
struct Effect { N need; int amount; };
struct Benefits { std::string_view label; std::array<Effect,3> effects; };
constexpr auto catalogue=[] {
    std::array<Benefits,int(A::Count)> list{};
    const auto add=[&](A a,std::string_view label,Effect first={},Effect second={},Effect third={}) {
        list[int(a)]={label,{first,second,third}};
    };
    add(A::Meal,"Filling / a little hydration");
    add(A::Soup,"Hydrates / light meal / warms up", {N::Stamina,260});
    add(A::Water,"Rehydrates / fills bladder");
    add(A::SlowSip,"Small drink / steadies attention",{N::Focus,290},{N::Quiet,270});
    add(A::Tea,"Hydrates / warms up / settles",{N::Focus,250});
    add(A::Fruit,"Light snack / some hydration",{N::Novelty,400});
    add(A::Oats,"Filling / restores a little stamina",{N::Stamina,570});
    add(A::Sleep,"Restores energy / eases stiffness");
    add(A::Nap,"Short rest / restores a little energy",{N::Eyes,700});
    add(A::Wash,"Face hygiene / refreshes attention",{N::Focus,590});
    add(A::Hands,"Hand hygiene / skin comfort",{N::Washing,390});
    add(A::Brush,"Oral care / freshens up",{N::Confidence,340});
    add(A::Floss,"Oral care / fine hand work",{N::Dexterity,315});
    add(A::Comb,"Hair care / restores confidence",{N::Confidence,900});
    add(A::NailCare,"Nail care / easier fine work",{N::Dexterity,700});
    add(A::Shower,"Washes / warms / costs privacy",{N::Privacy,-420},{N::Confidence,950});
    add(A::Clothes,"Clean clothes / confidence",{N::Confidence,740});
    add(A::Socks,"Eases feet / cleaner clothes",{N::Clothing,1590});
    add(A::Laundry,"Clean clothes / costs stamina",{N::Tidiness,1510},{N::Stamina,-380},{N::Hydration,-180});
    add(A::Sweep,"Tidier room / light movement",{N::Movement,1450},{N::Stamina,-335});
    add(A::Basin,"Cleans basin / tidies corner",{N::Tidiness,1450},{N::Stamina,-210});
    add(A::Shoes,"Shoe care / sense of purpose",{N::Purpose,660});
    add(A::Walk,"Movement / less stiffness",{N::Stamina,-380},{N::Focus,720});
    add(A::Stretch,"Eases stiffness / light movement",{N::Stamina,-160},{N::Quiet,320});
    add(A::Exercise,"Builds movement / tiring and thirsty",{N::Food,-360},{N::Confidence,740});
    add(A::Breathe,"Settles attention / eases tension",{N::Quiet,930},{N::Confidence,420});
    add(A::Daylight,"Outdoor view / light and eye rest",{N::Light,1420},{N::Eyes,700});
    add(A::Read,"Novelty / learning / eye strain",{N::Learning,1250},{N::Focus,390});
    add(A::Plan,"Routine / purpose and control",{N::Purpose,1260},{N::Autonomy,980});
    add(A::Draw,"Hand skill / expression",{N::Expression,1650},{N::Novelty,850});
    add(A::Puzzle,"Focus / confidence / eye strain",{N::Confidence,850},{N::Eyes,-350});
    add(A::Study,"Learning / purpose / eye strain",{N::Purpose,940},{N::Eyes,-640});
    add(A::Music,"Expression / novelty",{N::Novelty,1150},{N::Focus,470});
    add(A::Photo,"Family connection / reflection",{N::Expression,910});
    add(A::Mend,"Dexterity / repairs clothes",{N::Clothing,1460},{N::Eyes,-310});
    add(A::Reflect,"Confidence / clears the head",{N::Quiet,660},{N::Focus,510});
    add(A::RestLegs,"Stamina / eases stiffness",{N::Posture,1400},{N::Sleep,420});
    add(A::FootSoak,"Soothes feet / warmth and skin",{N::Warmth,720},{N::Skin,390});
    add(A::MemoryGame,"Focus / confidence / novelty",{N::Novelty,670});
    add(A::CallHome,"Family connection / companionship");
    return list;
}();
}
std::string_view Game::activityEffects(Action action) const {
    return balanced_ ? catalogue.at(int(action)).label : std::string_view{};
}
void Game::balanceActivity(Action action) {
    for(const auto effect:catalogue.at(int(action)).effects)
        if(effect.amount) relief(effect.need,effect.amount);
}
}
