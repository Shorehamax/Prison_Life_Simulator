#include "sim.hpp"
#include <algorithm>

namespace wd {
namespace {
using K=StorageKind;
using S=StorageSite;
using O=StorageAction;
constexpr std::array propertyWeights{95,220,310,350,270,190,45,130,12,70,190,260};
constexpr std::array tradeWeights{90,250,100,220,140,15,90,540,180,24};
constexpr std::array kitKeys{
    storageId(K::Food,26),storageId(K::Supply,int(Supply::Thread)),storageId(K::Property,2),
    storageId(K::Trade,9),storageId(K::Trade,8),storageId(K::Trade,7),storageId(K::Gear,0),
    storageId(K::Gear,1),storageId(K::Gear,2),storageId(K::Gear,3),storageId(K::Gear,4),storageId(K::Gear,5)
};
int cellSlot(S site) {return site==S::Team ? 1 : 0;}
}

int Game::storageTier(S site) const {return storage_.capacityTier[cellSlot(site)];}
bool Game::capacityOrdered(S site) const {return storage_.capacityOrders[cellSlot(site)]!=0;}
int Game::capacityOrderPrice(S site) const {return (site==S::Team ? 24 : 18)+storageTier(site)*16;}

bool Game::canAccessStorage(S site) const {
    if(!storageEnabled() || phase_!=Phase::Playing || encounters_.duel>=0) return false;
    if(site==S::Carry) return true;
    if(plan_.live || confined() || shopping() || atWork() || exitSceneProgress()<1) return false;
    if(site==S::Team) return field_.enabled && (publicPlace()==PublicPlace::Cell || publicPlace()==PublicPlace::Common);
    return publicPlace()==PublicPlace::Cell;
}

std::string Game::storageName(int id) const {
    const int item=storageItem(id);
    switch(storageKind(id)) {
        case K::Food: return item<foodCount ? foods[item].name : "";
        case K::Property: return item<int(properties.size()) ? properties[item].name : "";
        case K::Supply: return item<int(supplies.size()) ? supplies[item].name : "";
        case K::Wash: return item==0 ? "Body wash" : item==1 ? "Shampoo" : "";
        case K::Garment: return item<garmentCount ? garments[item].name : "";
        case K::Gear: return item<int(arenaGear.size()) ? arenaGear[item].name : "";
        case K::Trade: return item<int(tradeItems.size()) ? tradeItems[item].name : "";
        case K::Find: return item<cashFind-4 ? findNames[item+4] : "";
        case K::Note: return noteTitle(item);
        case K::Operation: return item<operationGearCount ? operationGearNames[item] : "";
    }
    return {};
}

int Game::storageKitId(int kit) {return kitKeys.at(kit);}

std::string_view Game::storageHint(int id) const {
    const int item=storageItem(id);
    switch(storageKind(id)) {
        case K::Food:
            if(item==26) return "A fresh apple to take the edge off hunger.";
            if(item==27) return "A piece of bread to save for a light meal.";
            if(item==31) return "A cold snack with enough substance to tide Eli over.";
            switch(foods.at(item).kind) {
                case FoodKind::Meal: return "A full meal to eat when Eli is hungry.";
                case FoodKind::Soup: return "A warm soup that helps with hunger and thirst.";
                case FoodKind::Sweet: return "Something sweet for a change of pace after a meal.";
                case FoodKind::Snack: return "A small portion to tide Eli over between meals.";
            }
            break;
        case K::Property: return properties.at(item).use;
        case K::Supply: {
            constexpr std::array uses{"For washing at the basin or taking a soapy shower.","For brushing Eli's teeth at the sink.",
                "For letters, sketches and other writing at the desk.","For cleaning between Eli's teeth at the sink.",
                "A fresh pair to change into in the cell.","For washing clothes and other washable belongings.",
                "Use a clean cloth on dusty or dirty surfaces.","For cleaning and polishing the shoes Eli wears.",
                "For repairing fabric or putting together a small sewing project."};
            return uses.at(item);
        }
        case K::Wash: return item==0 ? "Use a portion to wash more thoroughly in the shower." : "Use a portion to wash Eli's hair in the shower.";
        case K::Garment: return garments.at(item).hint;
        case K::Gear: return item==5 ? "Cartridges used with an equipped firearm." : "Equipment Eli can choose to use in an encounter.";
        case K::Trade: return tradeItems.at(item).description;
        case K::Find: {
            constexpr std::array uses{"A small keepsake. Give it away or keep it for luck.","Mark routes and landmarks with chalk.",
                "A small picture to look at, trade or give away.","A pocket book of dates and facts to leaf through.",
                "An embroidered keepsake that can be traded or given away.","A carved piece that makes a good gift for someone who likes chess.",
                "A folded keepsake made from scrap paper.","Short riddles to read in a quiet moment."};
            return uses.at(item);
        }
        case K::Note: return "A written clinic report. Return it to the cell locker to read it under Clinic reports.";
        case K::Operation: return std::array<std::string_view,operationGearCount>{
            "Worn on a quiet operation to pass as maintenance staff for a short time.",
            "Conceals a participant's face during a loud operation.",
            "A single-use game item that briefly pauses corridor cameras.",
            "A single-use game item that briefly shows patrols on the current floor."}.at(item);
    }
    return {};
}

int Game::itemWeight(int id) const {
    const int item=storageItem(id);
    if(item<0) return 0;
    switch(storageKind(id)) {
        case K::Food:
            if(item>=foodCount) return 0;
            if(item==26) return 190;
            if(item==27) return 310;
            if(item==31) return 220;
            switch(foods[item].kind) {
                case FoodKind::Meal: return 490;
                case FoodKind::Soup: return 370;
                case FoodKind::Sweet: return 165;
                case FoodKind::Snack: return 240;
            }
            return 0;
        case K::Property: return item<int(propertyWeights.size()) ? propertyWeights[item] : 0;
        case K::Supply: {
            constexpr std::array weights{115,90,34,50,120,130,95,42,66,55,190,90};
            return item<int(supplies.size()) ? weights[item%weights.size()] : 0;
        }
        case K::Wash: return item<2 ? 245 : 0;
        case K::Garment: return item<garmentCount ? std::array{330,515,890}[int(garments[item].kind)]+25*garments[item].style : 0;
        case K::Gear: return item<int(arenaGear.size()) ? gearWeight[6+item] : 0;
        case K::Trade: return item<int(tradeWeights.size()) ? tradeWeights[item] : 0;
        case K::Find: return item<cashFind-4 ? findWeight[item+4] : 0;
        case K::Note: return item<65536 ? 14 : 0;
        case K::Operation: return item<operationGearCount ? std::array{610,85,180,360}[item] : 0;
    }
    return 0;
}

int Game::rawCellCount(int id) const {
    const int item=storageItem(id);
    if(itemWeight(id)<=0) return 0;
    switch(storageKind(id)) {
        case K::Food: return prison_.pantry[item];
        case K::Property: return inventory_[item];
        case K::Supply: return supplies_[item];
        case K::Wash: return service_.washSupplies[item];
        case K::Garment: return service_.wardrobe[item].state==GarmentState::InLocker &&
            service_.pendingGarment!=item && service_.worn[int(garments[item].kind)]!=item;
        case K::Gear: return encounters_.gear[item];
        case K::Trade: return tradeStock_[item];
        case K::Find: return field_.collectibles[item];
        case K::Note: return !noteTitle(item).empty();
        case K::Operation: return atlas_.board.cellKit[item];
    }
    return 0;
}

int Game::sharedKitIndex(int id) const {
    const auto entry=std::ranges::find(kitKeys,id);
    return entry==kitKeys.end() ? -1 : int(entry-kitKeys.begin());
}

int Game::storedCount(S site,int id) const {
    if(site==S::Cell) {
        const auto count=rawCellCount(id);
        if(storageKind(id)!=K::Note || !count) return count;
        if(storedCount(S::Team,id) || storedCount(S::Carry,id)) return 0;
        const auto& board=atlas_.board;
        if(board.enabled && (std::ranges::any_of(board.shipments,[&](const auto& s){return s.item.id==id;}) ||
            std::ranges::find(board.heldGoods,id,&StoredItem::id)!=board.heldGoods.end() ||
            std::ranges::any_of(board.members,[&](const auto& member) {
                return std::ranges::find(member.locker,id,&StoredItem::id)!=member.locker.end();
            }))) return 0;
        return 1;
    }
    if(site==S::Team) {
        if(const int kit=sharedKitIndex(id);kit>=0) return plan_.shared[kit];
        if(storageKind(id)==K::Find && itemWeight(id)>0) return field_.reserve[storageItem(id)];
    }
    const auto& items=site==S::Carry ? storage_.carry : storage_.shared;
    return int(std::ranges::count(items,id,&StoredItem::id));
}

std::vector<int> Game::storedItems(S site) const {
    std::vector<int> visible;
    if(site==S::Cell) {
        constexpr std::array counts{foodCount,int(properties.size()),int(supplies.size()),2,garmentCount,
            int(arenaGear.size()),int(tradeItems.size()),cashFind-4};
        for(int kind=0;kind<int(counts.size());++kind)
            for(int i=0;i<counts[kind];++i) {
                const int id=storageId(K(kind),i);
                if(storedCount(site,id)>0) visible.push_back(id);
            }
        for(int i=0;i<operationGearCount;++i) if(atlas_.board.cellKit[i]) visible.push_back(storageId(K::Operation,i));
        for(int id:lockerNotes()) if(storedCount(site,storageId(K::Note,id))) visible.push_back(storageId(K::Note,id));
    } else {
        const auto& items=site==S::Carry ? storage_.carry : storage_.shared;
        for(const auto& unit:items) visible.push_back(unit.id);
        if(site==S::Team) {
            for(int item:kitKeys) if(storedCount(site,item)>0) visible.push_back(item);
            for(int i=0;i<cashFind-4;++i) if(field_.reserve[i]) visible.push_back(storageId(K::Find,i));
        }
        std::ranges::sort(visible);
        visible.erase(std::unique(visible.begin(),visible.end()),visible.end());
    }
    return visible;
}

int Game::storageWeight(S site) const {
    int grams=0;
    for(int id:storedItems(site)) grams+=itemWeight(id)*storedCount(site,id);
    return grams;
}
int Game::storageCapacity(S site) const {
    if(site==S::Carry) return std::max(0,packCapacity(eliSlot)-packWeight(eliSlot)+storageWeight(site));
    return site==S::Cell ? 30000+storageTier(site)*15000 : 17500+storageTier(site)*14500;
}
int Game::canStow(S site,int id) const {
    const int unit=itemWeight(id);
    if(unit<=0) return 0;
    const int room=storageCapacity(site)-storageWeight(site);
    if(storageKind(id)==K::Garment) {
        if(storedCount(site,id) || (site==S::Cell && service_.wardrobe[storageItem(id)].state!=GarmentState::Missing))
            return 0;
        return room>=unit;
    }
    const int maxUnits=storageKind(id)==K::Note ? 1 :
        site==S::Cell && storageKind(id)==K::Trade ? 9 :
        site==S::Cell && storageKind(id)==K::Property && !properties[storageItem(id)].consumed ? 1 : 99;
    return std::clamp(maxUnits-storedCount(site,id),0,std::max(0,room/unit));
}

StoredItem Game::takeStored(S site,int id) {
    StoredItem unit{id};
    const int i=storageItem(id);
    if(site==S::Team && sharedKitIndex(id)>=0) --plan_.shared[sharedKitIndex(id)];
    else if(site==S::Team && storageKind(id)==K::Find) {
        --field_.reserve[i];unit.condition=field_.reserveCondition.take(i);
    } else if(site!=S::Cell) {
        auto& units=site==S::Carry ? storage_.carry : storage_.shared;
        auto it=std::ranges::find(units,id,&StoredItem::id);
        unit=*it;units.erase(it);
    } else switch(storageKind(id)) {
        case K::Food: --prison_.pantry[i];break;
        case K::Property: --inventory_[i];break;
        case K::Supply: --supplies_[i];break;
        case K::Wash: --service_.washSupplies[i];break;
        case K::Garment: unit.condition=service_.wardrobe[i].soil;service_.wardrobe[i]={};break;
        case K::Gear: --encounters_.gear[i];break;
        case K::Trade: --tradeStock_[i];break;
        case K::Find: --field_.collectibles[i];unit.condition=field_.carriedCondition.take(i);break;
        case K::Note: break;
        case K::Operation: --atlas_.board.cellKit[i];break;
    }
    return unit;
}

void Game::stowItem(S site,StoredItem unit) {
    const int i=storageItem(unit.id);
    if(site==S::Team && sharedKitIndex(unit.id)>=0) ++plan_.shared[sharedKitIndex(unit.id)];
    else if(site==S::Team && storageKind(unit.id)==K::Find) {
        ++field_.reserve[i];field_.reserveCondition.pieces[i].push_back(unit.condition);
    } else if(site!=S::Cell) (site==S::Carry ? storage_.carry : storage_.shared).push_back(unit);
    else switch(storageKind(unit.id)) {
        case K::Food: ++prison_.pantry[i];break;
        case K::Property: ++inventory_[i];break;
        case K::Supply: ++supplies_[i];break;
        case K::Wash: ++service_.washSupplies[i];break;
        case K::Garment: service_.wardrobe[i]={GarmentState::InLocker,unit.condition};break;
        case K::Gear: ++encounters_.gear[i];break;
        case K::Trade: ++tradeStock_[i];break;
        case K::Find: ++field_.collectibles[i];field_.carriedCondition.pieces[i].push_back(unit.condition);break;
        case K::Note: break;
        case K::Operation: ++atlas_.board.cellKit[i];break;
    }
}

bool Game::installationPending() const {
    return storage_.fittingOrders.any() || storage_.gymOrders || storage_.capacityOrders[0] || storage_.capacityOrders[1] ||
        std::ranges::any_of(storage_.residentOrders,[](int n){return n>0;});
}
void Game::finishInstallations() {
    if(!installationPending()) return;
    for(int i=0;i<int(cellUpgrades.size());++i) if(storage_.fittingOrders.test(i)) {
        storage_.fittingOrders.reset(i);upgrades_.set(i);log(Kind::CellImproved,{},i);
    }
    encounters_.cellEquipment|=int(storage_.gymOrders);storage_.gymOrders=0;
    for(int i=0;i<2;++i) if(storage_.capacityOrders[i]) {
        ++storage_.capacityTier[i];storage_.capacityOrders[i]=0;
    }
    for(int id=0;id<inmateCount;++id) if(storage_.residentOrders[id]) {
        ++storage_.residentFittings[id];storage_.residentOrders[id]=0;
    }
    subtitle_={"","Duty desk","The installation crew signed off the orders. The fittings are ready to use.",tick_+250};
}

std::string Game::storageAction(int code) {
    if(code<0 || phase_!=Phase::Playing || !operations_) return "Storage is unavailable.";
    const int option=(code/1048576)%16,id=code%1048576;
    const auto action=O(code/16777216);
    const auto record=[&]{input_.push_back({tick_,Action::Count,38,code});};
    if(action==O::Enable && code==0) {
        if(!storageEnabled() && !plan_.live) {record();storage_.enabled=true;}
        return {};
    }
    if(!storageEnabled()) return "Storage is unavailable.";
    if(action==O::OrderCapacity) {
        if(id || (option!=int(S::Cell) && option!=int(S::Team)) || !tradeBarrier().empty()) return "Order storage fittings at the prison shop.";
        const auto site=S(option);
        if(storageTier(site)>=3) return "This locker already has its largest fittings.";
        if(capacityOrdered(site)) return "An installer already has this order.";
        const int cost=capacityOrderPrice(site);
        if(credits_<cost) return "The fitting costs "+std::to_string(cost)+" credits.";
        record();credits_-=cost;prison_.wallet+=cost;
        storage_.capacityOrders[cellSlot(site)]=1;
        return "Order paid. The locker expands when the installation shift finishes.";
    }
    if(itemWeight(id)<=0) return "This item is unavailable.";
    if(action==O::Move || action==O::MoveStack) {
        if(option>=9) return "Choose an available storage space.";
        const auto from=S(option/3),to=S(option%3);
        if(from==to || !canAccessStorage(from) || !canAccessStorage(to)) return "That storage space is out of reach.";
        if((from==S::Team || to==S::Team) && !field_.ledgerOpen) return "Open today's team transfer ledger first.";
        const int count=std::min({storedCount(from,id),canStow(to,id),action==O::Move ? 1 : 99});
        if(count<=0) return storedCount(from,id) ? "The destination has no room for this." : "This item has already been moved.";
        record();
        if(from==S::Team && plan_.leader>=0 && planRoll(100)>std::clamp(48+communityState_.contacts[plan_.leader].regard/2,10,95))
            return "The crew leader wants this kept in reserve.";
        for(int i=0;i<count;++i) stowItem(to,takeStored(from,id));
        return std::to_string(count)+" moved.";
    }
    if(action==O::Purchase) {
        if(option>int(S::Carry)) return "Choose delivery or carry.";
        const auto site=S(option);
        const int item=storageItem(id);
        const int units=storageKind(id)==K::Supply || storageKind(id)==K::Wash ||
            (storageKind(id)==K::Property && properties[item].consumed) ? 2 : 1;
        if(canStow(site,id)<units) return site==S::Carry ? "There isn't enough room in Eli's inventory." : "There isn't enough room in the cell locker.";
        if((storageKind(id)==K::Garment || (storageKind(id)==K::Property && !properties[item].consumed)) && storedCount(S::Carry,id))
            return "Eli already carries this item.";
        const auto before=input_.size();
        switch(storageKind(id)) {
            case K::Food: choosePublicFood(item,shopping() ? 4 : 2);break;
            case K::Property: buy(item);break;
            case K::Supply: buySupply(item);break;
            case K::Wash: homeAction(HomeAction::BuyWash,item);break;
            case K::Garment: homeAction(HomeAction::BuyGarment,item);break;
            case K::Trade: buyTradeItem(item);break;
            default: break;
        }
        if(input_.size()==before) return "The counter cannot fill this order. Check hours, stock, and credits.";
        // Record one complete checkout so replay includes the chosen destination.
        input_.resize(before);record();
        if(site==S::Carry) for(int i=0;i<units;++i) stowItem(site,takeStored(S::Cell,id));
        return site==S::Carry ? "Handed to Eli." : "Delivered to the cell locker.";
    }
    if(action==O::Eat && option==0 && canAccessStorage(S::Carry) && storedCount(S::Carry,id) &&
        (storageKind(id)==K::Food || (storageKind(id)==K::Property && storageItem(id)==10))) {
        const int dish=storageKind(id)==K::Food ? storageItem(id) : 26;
        const auto& food=foods[dish];
        if(need(Need::Food)>9400 && (food.kind!=FoodKind::Soup || need(Need::Hydration)>8700))
            return "Eli is too full to eat this just now.";
        record();takeStored(S::Carry,id);
        relief(Need::Food,food.hunger);relief(Need::Hydration,food.hydration);
        pickPrisonFood(dish,true);
        produceWaste(Waste::Food);
        return "Eli ate "+std::string(food.name)+" from his inventory.";
    }
    return "That action is unavailable.";
}
}
