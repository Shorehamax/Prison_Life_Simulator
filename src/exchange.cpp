#include "sim.hpp"
#include <algorithm>
#include <sstream>
#include <numeric>

namespace wd {
namespace {
constexpr std::array goodsValue{2,2,3,3,5,3,4,6,3,2,2,3,7,8,5,6};
bool clothing(int id){return id>=Game::exchangeClothes && id<Game::exchangeFinds;}
bool edible(int id){return id<=int(Goods::Yogurt) || id==int(Goods::Oats);}
}
void Game::stockExchange(int actor) {
    auto& c=communityState_.contacts[actor];
    auto& stock=field_.gifts[actor];
    if(stock.generation!=c.generation+1) {stock={};stock.generation=c.generation+1;}
    unsigned draw=seed_^((actor+1)*2654435761u)^((c.generation+1)*1597334677u);
    auto roll=[&](unsigned n){draw=draw*1664525u+1013904223u;return (draw>>8)%n;};
    int garment=int(roll(3))*6+int(roll(4));
    if(stock.clothes[garment].state==GarmentState::Missing) stock.clothes[garment]={GarmentState::InLocker,int(roll(6800))};
    if(roll(3)!=0) {
        const int n=roll(stock.objects.size());
        ++stock.objects[n];stock.condition.pieces[n].push_back(roll(3));
    }
}
int Game::exchangeStorageId(int id) {
    using K=StorageKind;
    constexpr std::array goods{storageId(K::Food,26),storageId(K::Food,27),storageId(K::Food,31),
        storageId(K::Property,8),storageId(K::Property,2),storageId(K::Property,9),
        storageId(K::Property,1),storageId(K::Property,3),storageId(K::Property,6),
        storageId(K::Supply,int(Supply::Paper)),storageId(K::Supply,int(Supply::Thread)),storageId(K::Property,11),
        storageId(K::Trade,9),storageId(K::Trade,5),storageId(K::Property,5),storageId(K::Property,4)};
    if(id<0 || id>=exchangeEmpty) return -1;
    if(id<exchangeClothes) return goods[id];
    if(id<exchangeFinds) return storageId(K::Garment,id-exchangeClothes);
    if(id<exchangeGear) return storageId(K::Find,id-exchangeFinds);
    return storageId(K::Gear,id-exchangeGear);
}

int Game::exchangeCarried(int id) const {
    if(!tradeTable_ || !storageEnabled()) return 0;
    int count=storedCount(StorageSite::Carry,exchangeStorageId(id));
    if(id==int(Goods::Apple)) count+=storedCount(StorageSite::Carry,storageId(StorageKind::Property,10));
    return count;
}

int Game::exchangeCarryId(int id) const {
    const int storage=exchangeStorageId(id);
    if(storedCount(StorageSite::Carry,storage)>0) return storage;
    if(id==int(Goods::Apple) && storedCount(StorageSite::Carry,storageId(StorageKind::Property,10)))
        return storageId(StorageKind::Property,10);
    return -1;
}

int Game::tradeMoney(int actor,bool mine) const {
    if(mine) return credits_;
    if(actor<0 || actor>=actorCount) return 0;
    return isWarden(actor) ? communityState_.contacts[actor].credits : prison_.people[actor].earnings;
}

bool Game::tradeWilling(int actor) const {
    if(!trading_ || phase_!=Phase::Playing || actor<0 || actor>=actorCount || !contactPresent(actor) ||
       encounters_.duel>=0 || plan_.live) return false;
    if(offerNearby() && socialLife_.caller==actor) return true;
    const auto& c=communityState_.contacts[actor];
    if(c.regard<=-30 || (isWarden(actor) && c.honesty>=84 && c.regard<30)) return false;
    const auto& memory=socialLife_.memory[actor];
    if(memory.generation==c.generation && memory.quietUntil>tick_) return false;
    if(tradeMoney(actor,false)==0 && std::ranges::none_of(exchangeOptions(actor,false),[](int item){return item!=exchangeEmpty;})) return false;
    if(c.regard>=75) return true;
    const auto routine=actorMovement(actor).activity;
    if(routine==ActorRoutine::Registration || routine==ActorRoutine::Working) return false;
    const auto& resident=prison_.people[isWarden(actor) ? 0 : actor];
    const int appetite=isWarden(actor) ? c.energy*100 : resident.hunger;
    const int mood=isWarden(actor) ? c.morale*100 : resident.mood;
    unsigned draw=seed_+unsigned(actor)*883u+unsigned(c.generation)*1177u+unsigned(calendarDay())*3137u;
    draw=(draw^(draw>>16))*0x7feb352du;draw=(draw^(draw>>15))*0x846ca68bu;
    const int inclination=std::array{76,81,43,46,67,34}[std::clamp(c.personality,0,5)];
    const int chance=std::clamp(inclination+c.regard/3+(appetite<4400 ? 12 : 0)+(mood<2700 ? -19 : 0),10,95);
    return int((draw^(draw>>16))%100u)<chance;
}

int Game::exchangeStock(int actor,int id,bool mine) const {
    if(id<0 || id>=exchangeEmpty || actor<0 || actor>=actorCount) return 0;
    if(id<exchangeClothes) return mine ? personalStock(Goods(id))+exchangeCarried(id) : communityState_.contacts[actor].possessions[id];
    if(id>=exchangeGear) return mine ? encounters_.gear[id-exchangeGear]+exchangeCarried(id) : gearAvailable(actor,id-exchangeGear);
    const auto* stock=personalGifts(actor);
    if(id>=exchangeFinds) return mine ? field_.collectibles[id-exchangeFinds]+exchangeCarried(id) : stock ? stock->objects[id-exchangeFinds] : 0;
    int n=id-exchangeClothes;
    return mine ? int(service_.wardrobe[n].state==GarmentState::InLocker && service_.pendingGarment!=n &&
        wornGarment(int(garments[n].kind))!=n)+exchangeCarried(id) : stock && stock->clothes[n].state==GarmentState::InLocker;
}
std::vector<int> Game::exchangeOptions(int actor,bool mine) const {
    std::vector<int> opts{exchangeEmpty};
    if(trading_ && contactPresent(actor)) for(int n=0;n<exchangeEmpty;++n) if(exchangeStock(actor,n,mine)>0) opts.push_back(n);
    return opts;
}
std::string Game::exchangeLabel(int id) const {
    if(id==exchangeEmpty) return "No item";
    if(id<exchangeClothes) return goodsNames[id];
    if(id<exchangeFinds) return garments[id-exchangeClothes].name;
    if(id<exchangeGear) return findNames[4+id-exchangeFinds];
    return arenaGear[id-exchangeGear].name;
}
int Game::exchangeWear(int actor,int id,bool mine,int copy) const {
    if(mine && exchangeCarried(id)>0) {
        const auto storage=exchangeStorageId(id);
        for(const auto& unit:storage_.carry) if(unit.id==storage) {
            if(copy==0) return unit.condition;
            --copy;
        }
    }
    if(clothing(id)) return mine ? service_.wardrobe[id-exchangeClothes].soil : field_.gifts[actor].clothes[id-exchangeClothes].soil;
    if(id>=exchangeFinds && id<exchangeGear)
        return (mine ? field_.carriedCondition : field_.gifts[actor].condition).next(id-exchangeFinds,copy);
    return 0;
}

std::string Game::exchangeCondition(int actor,int id,bool mine,int first,int count) const {
    if(!exchangeStock(actor,id,mine)) return {};
    if(id>=exchangeFinds && id<exchangeGear) {
        const auto grade=exchangeWear(actor,id,mine,first);
        for(int n=1;n<count;++n) if(exchangeWear(actor,id,mine,first+n)!=grade) return "Mixed wear";
        return std::array{"Battered","Used","Well kept"}[std::clamp(grade,0,2)];
    }
    if(!clothing(id)) return {};
    return clothingCondition(exchangeWear(actor,id,mine));
}
int Game::exchangeValue(int actor,int id,bool buyingFromEli,int copy) const {
    if(id==exchangeEmpty) return 0;
    const auto& c=communityState_.contacts[actor];
    const auto& body=prison_.people[isWarden(actor) ? 0 : actor];
    const int food=isWarden(actor) ? c.energy*100 : body.hunger,mood=isWarden(actor) ? c.morale*100 : body.mood;
    int value;
    if(id<exchangeClothes) {
        value=goodsValue[id];
        if(edible(id)) value+=std::max(0,(7000-food)/850);
        if(id==int(Goods::Tea)) value+=std::max(0,(7000-(isWarden(actor) ? c.energy*100 : body.thirst))/1100);
        if(id==int(Goods::Balm)) value+=isWarden(actor) ? 0 : std::max(0,(8000-body.health)/900);
        if(id==int(Goods::Puzzle) || id==int(Goods::Harmonica) || id==int(Goods::Sketchbook)) value+=std::max(0,(7000-mood)/1100);
    } else if(clothing(id)) {
        int n=id-exchangeClothes;
        const int soil=exchangeWear(actor,id,buyingFromEli);
        value=std::max(1,(garments[n].price+1)*(10000-std::clamp(soil,0,9000))/10000);
        if(soil<1900) {
            if(!isWarden(actor) && service_.residentHygiene[actor]<4500) value+=3;
            if(c.personality==1 || c.personality==4) value+=garments[n].style;
        }
    } else if(id<exchangeGear) {
        const int n=id-exchangeFinds;
        value=findValues[4+n]*std::array{55,100,145}[std::clamp(exchangeWear(actor,id,buyingFromEli,copy),0,2)]/100+std::max(0,(7000-mood)/1200);
    }
    else value=arenaGear[id-exchangeGear].price;
    const int stock=exchangeStock(actor,id,false);
    return std::max(1,value-std::min(4,std::max(0,stock-(buyingFromEli ? 0 : 1))));
}
void Game::moveExchangeItem(int actor,int id,bool toEli) {
    if(id==exchangeEmpty) return;
    int units=toEli ? 1 : -1;
    auto& stock=field_.gifts[actor];auto& e=encounters_;
    if(!toEli && exchangeCarried(id)>0) {
        const auto unit=takeStored(StorageSite::Carry,exchangeCarryId(id));
        if(id<exchangeClothes) ++communityState_.contacts[actor].possessions[id];
        else if(clothing(id)) {
            auto& garment=stock.clothes[id-exchangeClothes];
            const auto old=garment;
            garment={GarmentState::InLocker,unit.condition};
            if(old.state==GarmentState::InLocker) stowItem(StorageSite::Carry,{unit.id,old.soil});
        } else if(id<exchangeGear) {
            const int n=id-exchangeFinds;
            ++stock.objects[n];stock.condition.pieces[n].push_back(unit.condition);
        } else {
            if(e.vendorGeneration[actor]!=communityState_.contacts[actor].generation+1) {
                e.vendorGeneration[actor]=communityState_.contacts[actor].generation+1;e.sold[actor]={};
            }
            --e.sold[actor][id-exchangeGear];
        }
        return;
    }
    if(id<exchangeClothes) transferGood(actor,Goods(id),units);
    else if(clothing(id)) std::swap(stock.clothes[id-exchangeClothes],service_.wardrobe[id-exchangeClothes]);
    else if(id<exchangeGear) {
        const int n=id-exchangeFinds;
        if(toEli) stock.condition.moveTo(field_.carriedCondition,n);
        else field_.carriedCondition.moveTo(stock.condition,n);
        stock.objects[n]-=units;field_.collectibles[n]+=units;
    }
    else {
        if(e.vendorGeneration[actor]!=communityState_.contacts[actor].generation+1) {e.vendorGeneration[actor]=communityState_.contacts[actor].generation+1;e.sold[actor]={};}
        e.sold[actor][id-exchangeGear]+=units;e.gear[id-exchangeGear]+=units;
    }
}
void Game::exchangeDeal(int code) {
    if(phase_!=Phase::Playing || !field_.enabled) return;
    if(code==-2) {
        if(trading_ && !tradeTable_) {
            input_.push_back({tick_,Action::Count,35,code});tradeTable_=true;
        }
        return;
    }
    if(code==-1) {
        if(trading_) return;
        input_.push_back({tick_,Action::Count,35,code});trading_=true;
        for(int i=0;i<actorCount;++i) if(communityState_.contacts[i].onRoster) stockExchange(i);
        return;
    }
    if(!trading_ || code<0) return;
    int actor=code>>22,offered=(code>>16)&63,wanted=(code>>10)&63,cash=(code&1023)-511;
    if(offered>exchangeEmpty || wanted>exchangeEmpty || actor>=actorCount || !contactPresent(actor) || encounters_.duel>=0 || plan_.live) return;
    if(tradeTable_ && !tradeWilling(actor)) return;
    input_.push_back({tick_,Action::Count,35,code});
    auto& c=communityState_.contacts[actor];
    int& purse=isWarden(actor) ? c.credits : prison_.people[actor].earnings;
    auto say=[&](std::string words){contactLabel_=personName(actor);contactLine_=std::move(words);subtitle_={"",contactLabel_,contactLine_,tick_+240};};
    const bool garmentSwap=offered==wanted && clothing(offered);
    if((offered==wanted && !garmentSwap) || (offered==exchangeEmpty && cash<=0) || (wanted==exchangeEmpty && cash>=0)) {say("What are we exchanging? Put something on each side.");return;}
    if(offered!=exchangeEmpty && !exchangeStock(actor,offered,true)) {say("You haven't got that to hand.");return;}
    if(wanted!=exchangeEmpty && !exchangeStock(actor,wanted,false)) {say("I haven't got one to spare.");return;}
    if(cash>credits_ || -cash>purse) {say(cash>0 ? "That comes to more than you're carrying." : "I can't cover that many credits.");return;}
    if(!garmentSwap && clothing(offered) && exchangeStock(actor,offered,false)) {say("I've already got that exact garment.");return;}
    if(!garmentSwap && clothing(wanted) && service_.wardrobe[wanted-exchangeClothes].state!=GarmentState::Missing) {say("You've already got one of those in your wardrobe or laundry.");return;}
    if(wanted<exchangeClothes && personalStock(Goods(wanted))>=personalLimit(Goods(wanted))) {say("Your locker hasn't room for that.");return;}
    if(wanted<exchangeClothes && edible(wanted) && exchangeStock(actor,wanted,false)==1 && (isWarden(actor) ? c.energy*100 : prison_.people[actor].hunger)<3300 && !(offered<exchangeClothes && edible(offered))) {say("That's my last food. I need something I can eat in return.");return;}
    int offer=exchangeValue(actor,offered,true)+std::max(0,cash),ask=exchangeValue(actor,wanted,false)+std::max(0,-cash);
    if(offer<1 || offer+std::clamp(c.regard/30+(c.personality==0 ? 1 : c.personality==1 ? -1 : 0),-3,3)<ask) {
        if(clothing(offered) && service_.wardrobe[offered-exchangeClothes].soil>1900) say("Look at the condition. Wash it, or put some credits with it.");
        else if(offered>=exchangeFinds && offered<exchangeGear && field_.carriedCondition.next(offered-exchangeFinds)==0) say("That one has seen better days. What else can you put with it?");
        else if(offered!=exchangeEmpty && exchangeStock(actor,offered,false)>0) say("I've got some already. What else can you offer?");
        else say("I'd want a little more on your side for that deal.");
        return;
    }
    moveExchangeItem(actor,offered,false);
    if(!garmentSwap) moveExchangeItem(actor,wanted,true);
    credits_-=cash;purse+=cash;
    setContactRegard(actor,offer>=ask+3 ? 3 : 1);log(Kind::PersonalExchange,{},actor);
    auto receipt=[&](int item,int coins) {
        std::string line=item==exchangeEmpty ? "" : exchangeLabel(item);
        if(coins>0) line+=(line.empty() ? "" : " and ")+std::to_string(coins)+" cr";
        return line;
    };
    say("Deal. "+receipt(wanted,std::max(0,-cash))+" for you, "+receipt(offered,std::max(0,cash))+" for me.");
}

std::string Game::TradeBasket::encode() const {
    std::ostringstream out;
    out<<pay<<' '<<charge;
    for(int i=0;i<exchangeEmpty;++i) if(give[i] || want[i]) out<<' '<<i<<' '<<give[i]<<' '<<want[i];
    return out.str();
}

Game::TradeBasket Game::TradeBasket::decode(const std::string& data) {
    TradeBasket terms;
    std::istringstream in(data);
    if(!(in>>terms.pay>>terms.charge)) throw std::runtime_error("Invalid saved trade credits.");
    int last=-1,id;
    while(in>>std::ws && !in.eof()) {
        if(!(in>>id) || id<=last || id>=exchangeEmpty || !(in>>terms.give[id]>>terms.want[id]))
            throw std::runtime_error("Invalid saved trade item.");
        last=id;
    }
    return terms;
}

Game::TradeReply Game::proposeTrade(int actor,const TradeBasket& original) {
    if(!trading_ || phase_!=Phase::Playing || actor<0 || actor>=actorCount || !contactPresent(actor) || encounters_.duel>=0 || plan_.live)
        return {"We can't trade here."};
    if(tradeTable_ && !tradeWilling(actor)) return {"They aren't interested in trading right now."};
    auto& contact=communityState_.contacts[actor];
    int& purse=isWarden(actor) ? contact.credits : prison_.people[actor].earnings;
    if(original.pay<0 || original.charge<0 || original.pay>credits_) return {"Check the credits on your slip."};
    const int food=isWarden(actor) ? contact.energy*100 : prison_.people[actor].hunger;
    const int goodwill=std::clamp(contact.regard/30+(contact.personality==0)-(contact.personality==1),-3,3);
    auto terms=original;
    std::string reason;
    bool gives=false,wants=false;
    // Check both inventories before moving anything, including garments of the same style.
    for(int id=0;id<exchangeEmpty;++id) {
        const int g=terms.give[id],w=terms.want[id];
        if(!g && !w) continue;
        if(g<0 || w<0 || g>exchangeStock(actor,id,true) || w>exchangeStock(actor,id,false))
            return {"One of those quantities has changed. Check the two slips."};
        gives|=g>0;wants|=w>0;
        if(clothing(id)) {
            if(g && !w && exchangeStock(actor,id,false)) return {"I already own that style. Ask for mine if we're swapping copies."};
            if(w && !g && (service_.wardrobe[id-exchangeClothes].state!=GarmentState::Missing || exchangeCarried(id)))
                return {"Your wardrobe already has that style. Offer your spare if you want mine."};
        } else if(id<exchangeClothes && exchangeStock(actor,id,true)-g+w>personalLimit(Goods(id)))
            return {"There isn't room for all of that in your locker."};
        if(g && w && !clothing(id) && !(id>=exchangeFinds && id<exchangeGear))
            return {"Put identical goods on just one slip so I can see how many are changing hands."};
    }
    if((!gives && !wants) || (!gives && original.pay<=original.charge) || (!wants && original.charge<=original.pay))
        return {"Choose what each of us gets out of this."};
    if(terms.charge>purse) {terms.charge=purse;reason="I can only put up "+std::to_string(purse)+" credits.";}
    int meals=0,lastMeal=-1;
    for(int id=0;id<exchangeClothes;++id) if(edible(id)) {
        meals+=exchangeStock(actor,id,false)-terms.want[id]+terms.give[id];
        if(terms.want[id]) lastMeal=id;
    }
    if(food<3300 && meals==0 && lastMeal>=0) {
        --terms.want[lastMeal];
        reason="I'm keeping one "+exchangeLabel(lastMeal)+" for my next meal.";
    }
    auto hasReturn=[&]{return terms.charge>terms.pay || std::ranges::any_of(terms.want,[](int n){return n>0;});};
    if(!hasReturn()) return {reason+" Is there something else you'd take?"};

    auto bidLine=[&](const char* key) {
        const auto& lines=writing_->communityWords.at(key);
        unsigned pick=seed_+unsigned(actor)*31+unsigned(terms.pay)*7+unsigned(terms.charge);
        for(int i=0;i<exchangeEmpty;++i) pick=pick*33u+unsigned(terms.give[i]+3*terms.want[i]);
        return lines[pick%lines.size()];
    };
    long long shortfall=static_cast<long long>(terms.charge)-terms.pay-goodwill;
    for(int id=0;id<exchangeEmpty;++id) {
        for(int copy=0;copy<terms.give[id];++copy)
            shortfall-=std::max(1,exchangeValue(actor,id,true,copy)-std::min(3,copy));
        for(int copy=0;copy<terms.want[id];++copy) shortfall+=exchangeValue(actor,id,false,copy);
    }
    const bool quoted=offerNearby() && socialLife_.caller==actor && original.encode()==socialLife_.bid.encode();
    if(shortfall>0 && !quoted) {
        for(int id=exchangeClothes;id<exchangeGear;++id) if(terms.give[id]) {
            if(clothing(id) && exchangeWear(actor,id,true)>4200) {
                reason+=" I'd have to wash the "+exchangeLabel(id)+".";break;
            }
            if(id>=exchangeFinds && exchangeWear(actor,id,true)==0) {
                reason+=" That "+exchangeLabel(id)+" is pretty battered.";break;
            }
        }
        // First ask for another unit of a line Eli has actually put on the table.
        int extra=-1,best=0;
        for(int id=0;id<exchangeEmpty;++id) {
            int count=terms.give[id];
            if(count==0 || clothing(id) || count>=exchangeStock(actor,id,true) || terms.want[id]) continue;
            int value=std::max(1,exchangeValue(actor,id,true,count)-std::min(3,count));
            if(value>best && value<=shortfall+3) {extra=id;best=value;}
        }
        if(extra>=0) {
            ++terms.give[extra];shortfall-=best;
            reason+=" I could use another "+exchangeLabel(extra)+".";
        }
        if(shortfall>0 && terms.charge>0) {
            int trim=int(std::min<long long>(terms.charge,shortfall));
            if(!wants) trim=std::min(trim,std::max(0,terms.charge-terms.pay-1));
            if(trim) {terms.charge-=trim;shortfall-=trim;reason+=" I'd pay "+std::to_string(terms.charge)+" credits for that lot.";}
        }
        if(shortfall>0 && shortfall<=credits_-terms.pay) {
            terms.pay+=int(shortfall);
            reason+=" Add "+std::to_string(shortfall)+" credits and I'd take it.";
            shortfall=0;
        }
        // A cash-poor buyer can still make a smaller deal: retain pieces from the requested side.
        int kept=0,lastKept=-1;
        while(shortfall>0) {
            int keep=-1,price=0;
            for(int id=0;id<exchangeEmpty;++id) if(terms.want[id] && !terms.give[id]) {
                int value=exchangeValue(actor,id,false,terms.want[id]-1);
                if(value>price) {keep=id;price=value;}
            }
            if(keep<0) break;
            --terms.want[keep];shortfall-=price;
            if(!hasReturn()) break;
            ++kept;lastKept=keep;
        }
        if(kept>0) reason+=kept==1 ? " I'd keep one "+exchangeLabel(lastKept)+"." : " I'd keep "+std::to_string(kept)+" of the pieces you asked for.";
        if(shortfall>0 || !hasReturn()) return {socialLife_.enabled ? bidLine("bid_refusal") : "Those terms don't work for me. Try a smaller request or offer something in better condition."};
    }
    if(!reason.empty() && socialLife_.caller==actor) reason=bidLine("bid_review")+" "+reason;
    if(!reason.empty()) return {reason.front()==' ' ? reason.substr(1) : reason,terms};

    input_.push_back({tick_,Action::Count,36,actor,terms.encode()});
    for(int id=0;id<exchangeEmpty;++id) {
        const int g=terms.give[id],w=terms.want[id];
        if(g && w && id>=exchangeFinds && id<exchangeGear) {
            // Reserve the exact copies each side inspected before either stack receives new ones.
            const int n=id-exchangeFinds;
            auto& npc=field_.gifts[actor];
            FindCondition fromEli,fromNpc;
            if(tradeTable_) for(int copy=0;copy<g;++copy) {
                if(exchangeCarried(id)>0) fromEli.pieces[n].push_back(takeStored(StorageSite::Carry,exchangeCarryId(id)).condition);
                else {fromEli.pieces[n].push_back(field_.carriedCondition.take(n));--field_.collectibles[n];}
            }
            else {field_.carriedCondition.moveTo(fromEli,n,g);field_.collectibles[n]-=g;}
            npc.condition.moveTo(fromNpc,n,w);
            fromEli.moveTo(npc.condition,n,g);fromNpc.moveTo(field_.carriedCondition,n,w);
            npc.objects[n]+=g-w;field_.collectibles[n]+=w;
        } else {
            for(int i=0;i<g;++i) moveExchangeItem(actor,id,false);
            if(!clothing(id) || !g) for(int i=0;i<w;++i) moveExchangeItem(actor,id,true);
        }
    }
    credits_+=terms.charge-terms.pay;purse+=terms.pay-terms.charge;
    setContactRegard(actor,shortfall<=-3 ? 3 : 1);log(Kind::PersonalExchange,{},actor);
    contactLabel_=personName(actor);contactLine_="Deal. That's everything on both slips.";
    subtitle_={"",contactLabel_,contactLine_,tick_+240};
    if(socialLife_.enabled) {
        if(socialLife_.caller==actor) endBid();
        tellContact(actor,socialWords(actor,"trade_done"));
    }
    return {contactLine_,{},true};
}
}
