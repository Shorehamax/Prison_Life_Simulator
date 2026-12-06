#include "ui.hpp"
#include <fstream>
#include <iomanip>
#include <chrono>
#include <sstream>
#include <stdexcept>

namespace wd {
namespace {
constexpr Ink ink(unsigned value,float a=1) { return {
    ((value>>16)&255)/255.f,((value>>8)&255)/255.f,(value&255)/255.f,a}; }
constexpr auto night=ink(0x292c38), coal=ink(0x24323e), line=ink(0x45525c), pale=ink(0xf4eedc),
    muted=ink(0xa2aea0), gold=ink(0xe8ae73), paper=ink(0xf5e5c8), outline=ink(0xc5ae89),
    dark=ink(0x33343b), faded=ink(0x5a665a), evergreen=ink(0x386760), soft=ink(0xe1e7e6),
    reddish=ink(0x984f35), white=ink(0xfff9e9);
std::string visitStatus(Stage stage) {
    switch(stage) {
        case Stage::Approaching: return "Medical staff are on the way.";
        case Stage::Assessment: return "Medical staff are assessing Eli.";
        case Stage::Treatment: return "Medical staff are providing care.";
        case Stage::Leaving: return "Medical staff are leaving.";
        default: return "";
    }
}
std::string shortClock(const Game& g) {
    const auto clock=g.clock();
    return clock.substr(clock.size()-5);
}
}

Interface::Interface(const std::filesystem::path& asset) {
    std::ifstream f(asset/"type.txt");
    if(!(f>>atlasWidth_>>atlasHeight_>>fontSize_) || atlasWidth_<=0 || atlasHeight_<=0 || fontSize_<=0)
        throw std::runtime_error("Invalid bundled font metrics.");
    for(int i=0;i<380;++i) {
        int face{},code{};
        Glyph g;
        if(!(f>>face>>code>>g.x>>g.y>>g.w>>g.h>>g.left>>g.top>>g.advance) ||
           face<0 || face>=4 || code<32 || code>126 || g.x<0 || g.y<0 ||
           g.x+g.w>atlasWidth_ || g.y+g.h>atlasHeight_)
            throw std::runtime_error("Incomplete bundled font metrics.");
        faces_[face][code-32]=g;
    }
}
void Interface::polygon(std::initializer_list<std::array<float,2>> points,Ink color) {
    if(points.size()<3) return;
    const auto* p=points.begin();
    auto push=[&](auto v) { vertices_->push_back({v[0]*scale_,v[1]*scale_,-1,-1,color}); };
    for(std::size_t i=1;i+1<points.size();++i) { push(p[0]);push(p[i]);push(p[i+1]); }
}
void Interface::rect(Rect box,Ink color) {
    polygon({{box.x,box.y},{box.x+box.w,box.y},{box.x+box.w,box.y+box.h},{box.x,box.y+box.h}},color);
}
void Interface::point(float x,float y,float r,Ink color) {
    for(int i=0;i<22;++i) {
        const float a=i*2*pi/22,b=(i+1)*2*pi/22;
        polygon({{x,y},{x+r*std::cos(a),y+r*std::sin(a)},{x+r*std::cos(b),y+r*std::sin(b)}},color);
    }
}
void Interface::rule(float x,float y,float w,Ink color) { rect({x,y,w,1},color); }
void Interface::border(Rect r,Ink c) {
    rule(r.x,r.y,r.w,c); rule(r.x,r.y+r.h-1,r.w,c);
    rect({r.x,r.y,1,r.h},c); rect({r.x+r.w-1,r.y,1,r.h},c);
}
float Interface::measure(std::string_view words,float size,int face) const {
    float width=0;
    for(unsigned char c:words) if(c>=32 && c<=126) width+=faces_[face][c-32].advance*size/fontSize_;
    return width;
}
float Interface::label(float x,float y,std::string_view words,float size,Ink color,int face) {
    const float ratio=size/fontSize_;
    for(unsigned char c:words) {
        if(c<32 || c>126) continue;
        const auto& g=faces_[face][c-32];
        if(g.w && g.h) {
            const float l=x+g.left*ratio,r=l+g.w*ratio,t=y+g.top*ratio,b=t+g.h*ratio;
            const float left=textClip_ ? std::max(l,textClip_->x) : l;
            const float right=textClip_ ? std::min(r,textClip_->x+textClip_->w) : r;
            const float top=textClip_ ? std::max(t,textClip_->y) : t;
            const float bottom=textClip_ ? std::min(b,textClip_->y+textClip_->h) : b;
            if(right>left && bottom>top) {
                const auto u=[&](float edge) {return (g.x+(edge-l)/ratio)/atlasWidth_;};
                const auto v=[&](float edge) {return (g.y+(edge-t)/ratio)/atlasHeight_;};
                const UiVertex points[]={{left*scale_,top*scale_,u(left),v(top),color},{right*scale_,top*scale_,u(right),v(top),color},
                    {right*scale_,bottom*scale_,u(right),v(bottom),color},{left*scale_,bottom*scale_,u(left),v(bottom),color}};
                for(int i:{0,1,2,0,2,3}) vertices_->push_back(points[i]);
            }
        }
        x+=g.advance*ratio;
    }
    return x;
}
std::vector<std::string> Interface::wrap(std::string_view words,float size,float width,int face) const {
    std::vector<std::string> result;
    std::istringstream input{std::string(words)};
    for(std::string paragraph;std::getline(input,paragraph);) {
        std::istringstream row(paragraph);
        std::string line;
        for(std::string word;row>>word;) {
            std::string next=line.empty() ? word : line+" "+word;
            if(!line.empty() && measure(next,size,face)>width) { result.push_back(std::move(line)); line=word; }
            else line=std::move(next);
        }
        result.push_back(std::move(line));
    }
    return result;
}
bool Interface::bind(Rect box,Command command,int n) {
    const bool hovered=box.contains(mouseX_,mouseY_) || focus_==static_cast<int>(controls_.size());
    controls_.push_back({box,command,n});
    return hovered;
}
void Interface::toggle(Rect b,std::string_view name,Command command,int n,bool state) {
    const bool hot=bind(b,command,n);
    illustratedCard(b,hot ? line : coal,7);
    label(b.x+7,b.y+b.h*.5f+4,name,12,pale,1);
    const float x=b.x+b.w-34,y=b.y+b.h*.5f;
    round({x,y-7,28,14},7,night);round({x+1,y-6,26,12},6,state ? gold : line);
    point(x+(state ? 20 : 6),y,5,state ? night : white);
}
void Interface::illustratedCard(Rect box,Ink fill,float radius) {
    const auto edge=ink(0x34303a);
    round({box.x+1,box.y+2,box.w,box.h},radius,ink(0x1d1924,.42f));
    round(box,radius,edge);
    round({box.x+1.6f,box.y+1.5f,box.w-3.2f,box.h-3.3f},std::max(1.f,radius-1.4f),fill);
}
void Interface::button(Rect box,std::string_view words,Command command,int n,bool selected,bool light,bool strong) {
    const bool hovered=bind(box,command,n);
    const auto key=(std::uint64_t(unsigned(command))<<32)|unsigned(n);
    float& progress=hoverLevels_[key];
    progress=still_ ? float(hovered) : mix(progress,float(hovered),1-std::exp(-uiDelta_*17.f));
    auto fill=light ? (selected ? ink(0x416964) : ink(0xf7e7c4)) : selected ? ink(0x46716b) : ink(0x445762);
    Ink text=light && !selected ? dark : pale;
    if(strong) {fill=light ? ink(0xa1503e) : ink(0xedbd77);text=light ? white : night;}
    const Ink glow=(strong || selected || !light) ? ink(0xffda97) : ink(0xf6c77d);
    const float k=progress*(light && !strong && !selected ? .73f : .25f);
    fill={mix(fill.r,glow.r,k),mix(fill.g,glow.g,k),mix(fill.b,glow.b,k),1};
    Rect face=box;face.y-=progress*1.3f;
    illustratedCard(face,fill,std::min(8.f,box.h*.26f));
    rule(face.x+8,face.y+3,std::max(0.f,face.w-16),ink(0xfff4da,.29f));
    if(focus_==static_cast<int>(controls_.size())-1) border({face.x+3,face.y+3,face.w-6,face.h-6},gold);
    const float size=std::min(13.f,13.f*(face.w-10)/std::max(1.f,measure(words,13,1)));
    label(face.x+(face.w-measure(words,size,1))*.5f,face.y+face.h*.5f+size*.34f,words,size,text,1);
}
void Interface::round(Rect b,float radius,Ink color) {
    const float r=std::min({radius,b.w*.5f,b.h*.5f});
    rect({b.x+r,b.y,b.w-2*r,b.h},color);
    rect({b.x,b.y+r,r,b.h-2*r},color);
    rect({b.x+b.w-r,b.y+r,r,b.h-2*r},color);
    for(int quadrant=0;quadrant<4;++quadrant) {
        const float x=b.x+((quadrant==0 || quadrant==3) ? b.w-r : r);
        const float y=b.y+(quadrant<2 ? b.h-r : r);
        constexpr int sides=5;
        for(int i=0;i<sides;++i) {
            const float a=(quadrant+i/float(sides))*pi*.5f;
            const float z=(quadrant+(i+1)/float(sides))*pi*.5f;
            polygon({{x,y},{x+r*std::cos(a),y+r*std::sin(a)},{x+r*std::cos(z),y+r*std::sin(z)}},color);
        }
    }
}
void Interface::icon(float x,float y,float size,Ink c,int type) {
    const auto r=[&](float l,float t,float w,float h){rect({x+l*size,y+t*size,w*size,h*size},c);};
    if(type==0) {
        border({x,y,size,size},c);
        for(float n:{.25f,.50f,.75f}) r(n,.08f,.065f,.84f);
        r(.04f,.46f,.92f,.05f);
    } else if(type==1) {
        polygon({{x+.11f*size,y+.47f*size},{x+.89f*size,y+.47f*size},{x+.73f*size,y+.77f*size},
            {x+.28f*size,y+.77f*size}},c);
        r(.29f,.81f,.42f,.08f); r(.43f,.19f,.08f,.17f); r(.59f,.14f,.08f,.19f);
    } else if(type==2) {
        border({x+.21f*size,y+.24f*size,size*.55f,size*.57f},c);
        border({x+.73f*size,y+.34f*size,size*.13f,size*.27f},c);
        r(.25f,.62f,.46f,.12f);
    } else if(type==3) {
        r(.12f,.24f,.08f,.54f);r(.16f,.62f,.73f,.10f);r(.81f,.48f,.08f,.30f);
        r(.24f,.48f,.23f,.10f);r(.51f,.40f,.31f,.18f);
    } else if(type==4) {
        r(.42f,.12f,.16f,.76f);r(.12f,.42f,.76f,.16f);
    } else {
        point(x+.50f*size,y+.50f*size,.28f*size,c);
    }
}
void Interface::header(const Game& g,const Screen& ui,float w) {
    if(g.operations() && !ui.legacyControls) {
        const auto back=ink(0x353b49), text=ink(0xf4f1e7), dim=ink(0xa4b4b3);
        rect({0,0,w,64},back);
        rect({0,59,w,5},ink(0x302c33));rule(0,59,w,ink(0xe4af76));
        round({18,11,39,39},9,ink(0x282936));round({20,12,35,35},8,ink(0xc58963));
        icon(27,19,21,ink(0xffe2a7),0);
        label(60,43,"Window Diary",26,text,2);
        const auto day=g.phase()==Phase::Ready ? std::string("Intake") : g.deathSentence() && g.phase()==Phase::Playing ?
            "Execution in "+g.deadlineCountdown() : "Day "+std::to_string(g.calendarDay()+1)+" of "+std::to_string(g.days());
        label(w-124-measure(day,12,1),39,day,12,dim,1);
        const auto clock=shortClock(g);
        label(w-145-measure(day,12,1)-measure(clock,25,2),43,clock,25,text,2);
        button({w-102,17,78,32},"Session",Command::SessionMenu,0,ui.panel==Panel::Session);
        return;
    }
    rect({0,0,w,87},night);
    rect({0,83,w,4},ink(0x976945));
    icon(27,25,34,gold,0);
    label(76,53,"Window Diary",34,pale,2);
    label(78,70,g.phase()==Phase::Ready ? "ADMISSIONS" : "RESIDENT JOURNAL",10,muted,1);
    if(g.phase()==Phase::Playing) {
        const float start=w*.34f;
        if(g.communal()) {
            button({start,28,86,32},"Timetable",Command::Daily,0,ui.panel==Panel::Daily);
            button({start+92,28,75,32},g.operations() ? "Locker" : "Pantry",g.operations() ? Command::Locker : Command::Pantry,0,
                ui.panel==Panel::Pantry || ui.panel==Panel::Locker);
            button({start+173,28,75,32},"Escape",Command::Escape,0,ui.panel==Panel::Escape);
            if(g.progressive()) button({start+254,28,82,32},"Progress",Command::Progress,0,ui.panel==Panel::Progress);
            if(g.facilityOpen(PublicPlace::Dining) && g.publicPlace()==PublicPlace::Cell)
                button({start,62,86,20},"Dining hall",Command::Facility,int(PublicPlace::Dining));
            if(g.facilityOpen(PublicPlace::Common) && g.publicPlace()==PublicPlace::Cell)
                button({start+92,62,75,20},"Common",Command::Facility,int(PublicPlace::Common));
            if(g.operations() && g.facilityOpen(PublicPlace::Showers) && g.publicPlace()==PublicPlace::Cell)
                button({start-79,62,75,20},"Showers",Command::Facility,int(PublicPlace::Showers));
            if(g.facilityOpen(PublicPlace::Shop) && !g.shopping())
                button({start+173,62,75,20},"Shop",Command::ShopEnter,0);
            if(g.hasCompany()) button({start+254,62,82,20},"People",Command::People,0,ui.panel==Panel::People);
            else if(g.community() && g.publicPlace()==PublicPlace::Cell && g.shift().job==Action::Count)
                button({start+254,62,82,20},"Sell property",Command::SellProperty,0,ui.panel==Panel::Sell);
        } else {
        button({start,28,86,32},g.enterprise() ? "Canteen" : "Property",Command::Market,0,ui.panel==Panel::Market || ui.panel==Panel::Supplies || ui.panel==Panel::Upgrades || ui.panel==Panel::Schedule);
        button({start+92,28,75,32},"Escape",Command::Escape,0,ui.panel==Panel::Escape);
        if(g.progressive()) button({start+173,28,82,32},"Progress",Command::Progress,0,ui.panel==Panel::Progress);
        }
    }
    if(g.phase()==Phase::Ready && g.enterprise() && !g.community()) button({w*.46f,28,153,32},
        g.communal() ? "Daily timetable" : "Canteen timetable",g.communal() ? Command::Daily : Command::Schedule,0,
        ui.panel==Panel::Schedule || ui.panel==Panel::Daily);
    const float right=w-240;
    label(right-measure(shortClock(g),22,2)-20,45,shortClock(g),22,pale,2);
    const Tick calendarDay=g.calendarDay()+1;
    std::string day="Day "+std::to_string(calendarDay);
    if(calendarDay<=g.days()) day+=" of "+std::to_string(g.days());
    if(g.phase()==Phase::Ready) day="Intake";
    else if(g.phase()==Phase::Executed) day="Execution recorded";
    else if(g.phase()==Phase::Escaped) day="Out of custody";
    else if(g.phase()==Phase::Released) day="Sentence complete";
    if(g.deathSentence() && g.phase()==Phase::Playing) day="Execution in "+g.deadlineCountdown();
    label(right-measure(day,12)-19,64,day,12,g.deathSentence() ? gold : muted);
    button({right,29,61,32},"Save",Command::Save,0);
    button({right+69,29,61,32},"Load",Command::Load,0);
    button({right+138,29,74,32},"Controls",Command::Help,0,ui.panel==Panel::Help);
}
void Interface::intake(const Game& g,const Screen& ui,Rect r,bool hasSave) {
    illustratedCard(r,paper,12);
    round({r.x+r.w-66,r.y+9,46,48},8,ink(0xbacabd));
    portrait(r.x+r.w-42,r.y+53,.22f,-1,false,ui.reduced);
    const float x=r.x+20,w=r.w-40;
    label(x,r.y+43,"Eli Mercer",30,dark,2);
    label(x,r.y+72,"Length of sentence",14,faded,1);
    const Rect field{x,r.y+84,w,42};
    bool hover=bind(field,Command::ChooseDays,0);
    illustratedCard(field,ui.editDays||hover ? soft : white,7);
    label(x+12,field.y+29,ui.daysText+(ui.editDays ? "|" : ""),22,dark,2);
    label(x+w-49,field.y+26,"days",14,faded);
    toggle({x,r.y+138,w,32},"Death sentence",Command::SentenceType,0,ui.deathSentence);
    label(x,r.y+190,ui.deathSentence ? "Escape before expiry or Eli will be executed." : "Survive to the end of the sentence for release.",13,ui.deathSentence ? reddish : faded);
    label(x,r.y+222,"Personal property",21,dark,2);
    label(x,r.y+244,"Choose up to "+std::to_string(g.packLimit())+" items to bring.",14,faded);
    const float bw=(w-8)*.5f;
    int slot=0;
    for(int i=0;i<int(properties.size());++i) {
        if(!g.canPack(i)) continue;
        const bool packed=(ui.packed&(1u<<i))!=0;
        const Rect b{x+(slot%2)*(bw+8),r.y+257+(slot/2)*37.f,bw,32};
        ++slot;
        bool hot=bind(b,Command::Pack,i);
        illustratedCard(b,packed ? evergreen : hot ? soft : white,6);
        label(b.x+8,b.y+22,properties[i].name,13,packed ? white : dark,1);
        if(packed) point(b.x+b.w-10,b.y+17,3,gold);
    }
    if(slot<12) {
        const float note=r.y+277+((slot+1)/2)*37.f;
        label(x,note,std::string(progressName(g.progressLevel())),14,evergreen,1);
        auto lines=wrap("More personal items become available as you progress through a sentence.",13,w);
        for(unsigned i=0;i<lines.size();++i) label(x,note+23+i*17.f,lines[i],13,faded);
    }
    if(!ui.notice.empty()) {
        auto lines=wrap(ui.notice,12,w);
        label(x,r.y+501,lines.front(),12,reddish,1);
    }
    const float y=r.y+r.h-95;
    button({x,y,w,43},"Begin Sentence",Command::Begin,0,true,true);
    const float half=(w-6)*.5f;
    button({x,y+51,hasSave ? half : w,29},"Watch tutorial",Command::Tutorial,0,false,true);
    if(hasSave) button({x+half+6,y+51,half,29},"Load session",Command::Load,0,false,true);
}
void Interface::shop(const Game& g,const Screen& ui,Rect r) {
    const float x=r.x+19,y=r.y,w=r.w-38;
    if(ui.legacyControls || !g.operations()) {
        label(x,y+25,"RESIDENT COUNTER",10,faded,1);
        label(x,y+56,g.communal() ? "Prison shop" : "Canteen",31,dark,2);
    }
    if(ui.legacyControls || !g.operations()) {
        const auto funds=std::to_string(g.credits())+" cr";
        label(x+w-measure(funds,16,1),y+52,funds,16,evergreen,1);
    }
    constexpr std::array tabs{"Property","Supplies","Upgrades","Permits","Shifts","Counter"};
    const float width=(w-10)/3.f;
    for(int i=0;i<(g.communal() ? int(tabs.size()) : 5);++i)
        button({x+(i%3)*(width+5),y+73+(i/3)*30,width,26},tabs[i],Command::ShopShelf,i,ui.shopShelf==i,true);
    const bool delivery=g.storageEnabled() && !ui.legacyControls;
    const std::array counts{int(properties.size()+tradeItems.size()),int(supplies.size())+(g.operations() && !ui.legacyControls ? 2 : 0),int(cellUpgrades.size())+(delivery ? 2 : 0),int(premiumJobs.size()),4,6};
    const int shelf=std::clamp(ui.shopShelf,0,g.communal() ? 5 : 4), pages=(counts[shelf]+4)/5, page=std::clamp(ui.shopPage,0,pages-1);
    if(delivery && (shelf<2 || shelf==5)) deliveryChoice(ui,{x,y+132,w,25});
    const float cardShift=delivery && (shelf<2 || shelf==5) ? 24 : 0;
    for(int row=0,i=page*5;i<counts[shelf] && row<5;++row,++i) {
        std::string name,description,price;
        Command action=Command::None;
        int argument=i;
        if(shelf==0 && i<int(properties.size())) {
            const auto& item=properties[i];
            name=item.name;description=item.use;
            price=g.stock(i) && !item.consumed ? "Owned" : std::to_string(item.price)+" cr";
            action=Command::Buy;
        } else if(shelf==0) {
            argument=i-int(properties.size());
            const auto& item=tradeItems[argument];
            name=item.name;description=item.description;
            price=item.price<0 ? "Workshop only" : std::to_string(item.price)+" cr";
            if(g.tradeStock(argument)>0) price+=" / "+std::to_string(g.tradeStock(argument));
            action=Command::Trade;
        } else if(shelf==1 && i>=int(supplies.size())) {
            const int wash=i-int(supplies.size());
            name=wash==0 ? "Body wash" : "Shampoo";
            description="Choose whether to use a portion at the shower.";
            price=std::to_string(3+wash)+" cr / 2";
            argument=int(HomeAction::BuyWash)*65536+wash;
            action=Command::HomeAction;
        } else if(shelf==1) {
            name=supplies[i].name;description=std::to_string(g.supplyStock(i))+" available";
            price=std::to_string(supplies[i].price)+" cr / 2";action=Command::BuySupply;
        } else if(shelf==2) {
            if(i<int(cellUpgrades.size())) {
                const auto& upgrade=cellUpgrades[i];
                name=upgrade.name;description=upgrade.effect;
                price=g.installed(CellUpgrade(i)) ? "Installed" : g.hasFittingOrder(i) ? "Awaiting installer" : std::to_string(upgrade.price)+" cr";
                action=Command::Install;
            } else {
                const auto site=i==int(cellUpgrades.size()) ? StorageSite::Cell : StorageSite::Team;
                name=site==StorageSite::Cell ? "Expand cell locker" : "Expand team locker";
                description="Extra shelves installed by a work crew.";
                price=g.storageTier(site)>=3 ? "Fully expanded" : g.capacityOrdered(site) ? "Awaiting installer" :
                    std::to_string(g.capacityOrderPrice(site))+" cr";
                action=Command::StorageOrder;argument=int(site);
            }
        } else if(shelf==3) {
            name=jobInfo(premiumJobs[i]).room;
            name[0]=char(name[0]-'a'+'A');
            const auto& permit=licences[i];
            price=g.licensed(premiumJobs[i]) ? "Unlocked" : permit.fee ? std::to_string(permit.fee)+" cr" : "Item only";
            description=permit.item>=0 ? std::string("Requires ")+tradeItems[permit.item].name : "Permit or Master docket";
            action=Command::Permit;
        } else if(shelf==5) {
            argument=26+i+4*64;name=foods[26+i].name;
            description="Pack for later";price=std::to_string(foods[26+i].price)+" cr";action=Command::Food;
        } else {
            constexpr std::array options{"Buy a shift","Exchange a voucher","Stamp and credits","Exchange a restricted board"};
            constexpr std::array terms{"Costs 7 credits","Uses a Shift voucher or Workshop token","Uses 3 credits and a Supply stamp","Uses one Restricted board"};
            name=options[i];description=terms[i];price="1 shift";action=Command::Quota;
        }
        if(g.communal() && ((action==Command::Buy && !g.vendorAvailable(0,argument)) ||
            (action==Command::BuySupply && !g.vendorAvailable(1,argument)) ||
            (action==Command::Trade && tradeItems[argument].price>=0 && !g.vendorAvailable(2,argument)))) price="Out of stock";
        const Rect card{x,y+142+cardShift+row*57.f,w,51};
        const bool hot=bind(card,action,argument);
        illustratedCard(card,hot ? soft : white,6);
        label(x+8,card.y+17,name,14,dark,1);
        label(x+w-8-measure(price,11,1),card.y+17,price,11,evergreen,1);
        auto notes=wrap(description,11,w-16);
        for(unsigned j=0;j<std::min<std::size_t>(2,notes.size());++j)
            label(x+8,card.y+32+12*j,notes[j],11,faded);
    }
    if(pages>1) {
        const float nav=y+431+cardShift;
        if(page>0) button({x,nav,60,27},"Prev",Command::ShopPage,-1,false,true);
        label(x+w*.5f-12,nav+17,std::to_string(page+1)+" / "+std::to_string(pages),12,faded);
        if(page+1<pages) button({x+w-60,nav,60,27},"Next",Command::ShopPage,1,false,true);
    }
    if(g.operations() && !ui.legacyControls) {
        if(delivery && !ui.notice.empty()) {
            float lineY=y+502;
            for(const auto& line:wrap(ui.notice,12,w)) {label(x,lineY,line,12,evergreen,1);lineY+=14;}
        }
        return;
    }
    if(g.operations()) {
        button({x,r.y+r.h-153,110,29},"Clothing rail",Command::Locker,4,false,true);
        lootOptions(g,x,r.y+r.h-119,w);
    } else if(g.communal()) lootOptions(g,x,r.y+r.h-119,w);
    const auto quota=g.operations() ? std::to_string(g.priorityChits())+" priority chit(s) for registration" :
        g.communal() ? std::to_string(g.planningSlots())+" booking slots for tomorrow" :
        std::to_string(g.shiftsLeft())+(g.shiftsLeft()==1 ? " shift left today" : " shifts left today");
    label(x,r.y+r.h-68,quota,13,evergreen,1);
    button({x,r.y+r.h-56,w,39},"Return to cell",Command::ShopLeave,0,false,true,true);
}
void Interface::lootOptions(const Game& g,float x,float y,float w) {
    const float width=(w-10)/3;
    for(int i=0;i<3;++i) if(g.mayTake(i)) {
        const auto names=wrap(lootName(g.sceneLoot(i)),10,width-10);
        const Rect tile{x+i*(width+5),y,width,43};
        const bool hot=bind(tile,Command::TheftStart,i);
        rect(tile,hot ? soft : white);border(tile,outline);
        label(tile.x+6,tile.y+11,"Risk taking",9,reddish,1);
        for(unsigned j=0;j<std::min<std::size_t>(2,names.size());++j)
            label(tile.x+6,tile.y+23+int(j)*10,names[j],10,dark);
    }
}
void Interface::theftOptions(const Game& g,float x,float y,float w) {
    const auto& puzzle=g.theft();
    label(x,y+23,"PRIVATE DECISION",10,faded,1);
    constexpr std::array names{"Timed symbols","Recall","Reverse recall","Advance each symbol","Reverse and shift",
        "Switch pairs","Alternating shifts","Move the last symbol","Reverse and alternate","Timed matching","Spot the symbol","Step backwards"};
    label(x,y+59,names.at(puzzle.challenge),25,dark,2);
    const bool reveal=g.tick()<puzzle.reveal;
    const auto clock=reveal ? puzzle.reveal : puzzle.deadline;
    label(x,y+94,g.theftItemName(),16,dark,1);
    const auto remaining=std::max<Tick>(0,clock-g.tick());
    label(x,y+126,std::string(reveal ? "Memorize / " : "Enter symbols / ")+std::to_string((remaining+29)/30)+" s",16,reddish,1);
    std::string instruction=puzzle.challenge ? std::string(g.theftInstructions()) : puzzle.rank>=5 ? "Reverse the order. Shift alternating symbols by one, then two places." :
        puzzle.rank>=4 ? "Reverse the order. Move each symbol one place." :
        puzzle.rank>=3 ? "Enter the symbols in reverse order." : "Enter the symbols in the same order.";
    float first=y+158;
    for(const auto& text:wrap(instruction,12,w)) {label(x,first,text,12,dark);first+=17;}
    constexpr std::array symbols{"Circle","Diamond","Bar","Cross"};
    label(x,first+12,"Order / Circle, Diamond, Bar, Cross",11,faded,1);
    for(int i=0;i<4;++i) {
        const Rect tile{x+(i%2)*(w+6)*.5f,first+30+(i/2)*44,(w-6)*.5f,38};
        if(!reveal) button(tile,std::to_string(i+1)+"  "+symbols[i],Command::TheftChoice,i,false,true);
    }
    if(reveal) for(int i=0;i<puzzle.length;++i) {
        const auto tile=(w-10)/5;
        const Rect mark{x+(i%5)*(tile+2),first+30+(i/5)*32,tile,26};
        rect(mark,soft);label(mark.x+3,mark.y+17,symbols[puzzle.sequence[i]],10,dark,1);
    }
    const auto progress=std::to_string(puzzle.entered)+" of "+std::to_string(puzzle.length)+" entered";
    label(x,first+137,progress,13,evergreen,1);
    rect({x,first+152,w,4},outline);
    const auto length=reveal ? puzzle.reveal-puzzle.started : puzzle.deadline-puzzle.reveal;
    rect({x,first+152,w*saturate(float(remaining)/std::max<Tick>(1,length)),4},reddish);
    if(!reveal && puzzle.challenge==9) {
        label(x,first+180,"Match "+std::string(symbols[puzzle.sequence[puzzle.entered]]),14,dark,1);
        label(x+w-90,first+180,g.theftBeatOpen() ? "Now" : "Wait for cue",13,g.theftBeatOpen() ? evergreen : faded,1);
    } else if(!reveal && puzzle.challenge==10) {
        label(x,first+180,"Find "+std::string(symbols[puzzle.sequence[puzzle.entered]]),14,dark,1);
    }
    float race=first+209;
    for(const auto rider:g.rivals()) if(rider.actor>=0 && g.community()) {
        label(x,race,g.personName(rider.actor)+" / approaching the same item",12,dark,1);
        const auto completion=saturate(float(g.tick()-puzzle.started)/std::max<Tick>(1,rider.finish-puzzle.started));
        rect({x,race+7,w,5},outline);rect({x,race+7,w*completion,5},reddish);
        race+=28;
    }
}
void Interface::sharedRoom(const Game& g,const Screen& ui,Rect r) {
    const float x=r.x+19,w=r.w-38,y=r.y;
    const auto place=g.publicPlace();
    const bool dining=place==PublicPlace::Dining;
    if(place==PublicPlace::Showers) {
        label(x,y+30,"WING HYGIENE",10,faded,1);
        label(x,y+57,"Shared showers",27,dark,2);
        if(g.current().request.action==Action::Shower)
            label(x,y+107,"Showering. The stall will be free again shortly.",13,evergreen,1);
        else {
            constexpr std::array choices{"Water rinse","Use soap","Use body wash","Use shampoo"};
            for(int i=0;i<4;++i) if(i==0 || g.hygieneStock(i)>0)
                button({x,y+98+i*43.f,w,36},choices[i],Command::HomeAction,
                    int(HomeAction::TakeShower)*65536+i,false,true,i==0);
        }
        button({x,r.y+r.h-55,w,36},"Return to the cell",Command::Facility,int(PublicPlace::Cell),false,true,true);
        return;
    }
    if(g.inCorner()) {
        label(x,y+30,"PRIVATE MEETING",10,faded,1);
        label(x,y+57,"Quiet corner",27,dark,2);
        label(x,y+95,"With "+g.personName(g.cornerGuest()),16,evergreen,1);
        button({x,y+118,w,36},"Open conversation",Command::People,0,ui.panel==Panel::People,true,true);
        if(g.incidentOpen()) button({x,y+165,w,33},"File an incident report",Command::FileIncident,0,false,true);
        button({x,r.y+r.h-55,w,36},"Return to the group",Command::Contact,8*int(CommunityAction::Leave),false,true,true);
        return;
    }
    constexpr std::array service{"Breakfast","Lunch","Dinner"};
    label(x,y+27,dining ? "MEAL COUNTER" : "OUTSIDE THE CELL",10,faded,1);
    label(x,y+57,dining ? "Dining hall" : "Common area",29,dark,2);
    const auto funds=std::to_string(g.credits())+" cr";
    label(x+w-measure(funds,16,1),y+56,funds,16,evergreen,1);
    const auto section=(w-10)/3;
    if(dining) button({x,y+75,section,27},"Menu",Command::PublicTab,0,ui.publicTab==0,true);
    button({x+(dining ? section+5 : 0),y+75,section,27},"People",Command::PublicTab,1,ui.publicTab==1 || (!dining && ui.publicTab==0),true);
    button({x+(dining ? 2 : 1)*(section+5),y+75,section,27},"Nearby items",Command::PublicTab,2,ui.publicTab==2,true);
    if(ui.publicTab==2) lootOptions(g,x,y+133,w);
    else if(dining && ui.publicTab==0) {
        const auto ix=g.mealService();
        label(x,y+124,ix<0 ? "Service closed" : service[ix],14,dark,1);
        if(g.mealQueued()) label(x,y+148,"Waiting in line.",13,faded,1);
        else if(g.mealReady()) label(x,y+148,"At the counter. One free choice per category.",12,evergreen,1);
        else button({x,y+136,w,28},"Join the free meal line",Command::Food,5*64,false,true,true);
        const auto menu=g.visibleMenu();
        for(int i=0;i<int(menu.size());++i) if(menu[i]>=0) {
            const int id=menu[i];
            const auto& f=foods[id];
            const float top=y+174+i*62;
            const Rect row{x,top,w,59};
            rect(row,white);border(row,outline);
            label(x+7,top+15,f.name,12,dark,1);
            const auto small=(w-18)/3;
            if(i!=4) {
                const auto available=g.foodBarrier(id,0);
                button({x+5,top+25,small,25},available.empty() ? "Free plate" :
                    available.find("run out")!=available.npos ? "Out" :
                    available.find("Already")!=available.npos ? "Served" : "Free",Command::Food,id,false,true);
            }
            button({x+8+small,top+25,small,25},"Eat / "+std::to_string(f.price),Command::Food,id+64,false,true);
            button({x+11+2*small,top+25,small,25},"Pack / "+std::to_string(f.price),Command::Food,id+128,false,true);
        }
    } else if(g.community()) {
        button({x,y+126,w,37},"Open conversations",Command::People,0,ui.panel==Panel::People,true,true);
        const auto people=g.scenePeople();
        for(unsigned i=0;i<people.size();++i) {
            const float band=y+185+i*28.f;
            const int actor=people[i];
            label(x,band,g.personName(actor),14,dark,1);
            label(x+w-57,band,g.isWarden(actor) ? "Warden" : "Resident",11,faded);
            rule(x,band+8,w,outline);
        }
    } else {
        const auto people=g.nearbyPrisoners();
        for(unsigned i=0;i<people.size();++i) {
            const auto& person=people[i];
            button({x+(i%3)*(section+5),y+124+(i/3)*39,section,33},person.name,Command::SelectInmate,person.id,ui.inmate==person.id,true);
        }
        if(std::any_of(people.begin(),people.end(),[&](auto p){return p.id==ui.inmate;})) {
            label(x,y+229,prisonerName(ui.inmate),16,evergreen,1);
            button({x,y+243,w,33},"Talk",Command::Social,ui.inmate,false,true);
            button({x,y+282,w,33},"Exchange information",Command::Social,ui.inmate+128,false,true);
            if(!dining) button({x,y+321,w,33},"Play ball",Command::Social,ui.inmate+64,false,true);
            button({x,y+360,w,33},"Risk taking belongings",Command::Social,ui.inmate+192,false,true);
        }
    }
    if(g.incidentOpen()) button({x,r.y+r.h-105,w,33},"Report incident to the warden",Command::FileIncident,0,false,true);
    if(g.diningPlate()>=0) {
        label(x,r.y+r.h-66,"Eating "+std::string(foods[g.diningPlate()].name),13,evergreen,1);
    }
    else button({x,r.y+r.h-55,w,36},"Return to cell",Command::Facility,int(PublicPlace::Cell),false,true,true);
}

void Interface::care(const Game& g,const Screen& ui,Rect r) {
    rect(r,paper);
    const float x=r.x+19,w=r.w-38, y=r.y;
    const auto& shift=g.shift();
    if(g.exitSceneProgress()<1.f) {
        label(x,y+48,g.escortedExit() ? "Escorted back" : "Returning to cell",26,dark,2);
        label(x,y+89,g.escortedExit() ? "An officer is walking Eli back to the wing." : "Eli is walking through the corridor.",14,faded);
        return;
    }
    if(g.theft().item>=0 && g.communal()) {theftOptions(g,x,y,w);return;}
    if(g.shopping()) {shop(g,ui,r);return;}
    if(g.publicPlace()!=PublicPlace::Cell) {sharedRoom(g,ui,r);return;}
    if(g.marketStage()!=MarketStage::Away) {
        label(x,y+56,g.marketStage()==MarketStage::Entering ? (g.communal() ? "To the shop" : "To the canteen") : "Back to the cell",27,dark,2);
        label(x,y+90,"Walking the corridor.",14,faded);
        return;
    }
    label(x,y+26,"ELI MERCER",10,faded,1);
    label(x,y+60,g.escapeRoute()>=0 ? "At the courtyard" : shift.job!=Action::Count ? "On shift" : "Daily care",29,dark,2);
    label(x+w-measure(std::to_string(g.credits())+" cr",15,1),y+57,std::to_string(g.credits())+" cr",15,evergreen,1);
    if(g.escapeRoute()>=0) {
        const int route=g.escapeRoute();
        label(x,y+98,escapeNames[route],20,dark,2);
        const char* questions[]={"Eli hesitates. How much does he have left to give?",
            "The others hesitate. Does Eli stay with them?", "An officer orders Eli back. How does he respond?"};
        float yy=y+139;
        for(auto& l:wrap(questions[route],17,w,2)) {label(x,yy,l,17,dark,2); yy+=24;}
        if(g.escapeDecision()<0) {
            const char* choices[][3]={{"Stay cautious","Press on despite fatigue","Return to custody"},
                {"Continue apart","Stay with the group","Return to custody"},{"Refuse violence","Risk a fatal clash","Surrender"}};
            for(int i=0;i<3;++i) button({x,yy+10+47*i,w,38},choices[route][i],Command::Decision,i,false,true,route==2 && i==1);
            label(x,yy+170,"Returning starts a one-day cooldown.",12,faded);
        } else label(x,yy+20,"Awaiting the outcome.",15,faded);
    } else if(g.theft().item>=0) {
        const auto& risk=g.theft();
        const int rank=tradeItems[risk.item].risk;
        label(x,y+94,tradeItems[risk.item].name,19,dark,1);
        const auto limit=g.tick()<risk.reveal ? risk.reveal : risk.deadline;
        label(x,y+131,(g.tick()<risk.reveal ? "Memorize / " : "Enter symbols / ")+
            std::to_string((limit-g.tick()+29)/30)+" s",16,reddish,1);
        label(x,y+160,rank==4 ? "Reverse, then move each symbol one place." : rank==3 ? "Enter the sequence in reverse." :
            "Enter the sequence in the same order.",12,dark);
        constexpr std::array names{"Circle","Diamond","Bar","Cross"};
        if(g.tick()<risk.reveal) {
            for(int i=0;i<risk.length;++i) {
                const float left=x+(i%4)*((w-12)/4+4);
                rect({left,y+182+(i/4)*32,(w-12)/4,26},soft);
                label(left+5,y+199+(i/4)*32,names[risk.sequence[i]],11,dark,1);
            }
        } else for(int i=0;i<4;++i) {
            button({x+(i%2)*(w+6)*.5f,y+187+(i/2)*47,(w-6)*.5f,40},std::to_string(i+1)+"  "+names[i],Command::TheftChoice,i,false,true);
        }
        label(x,y+298,"Entered "+std::to_string(risk.entered)+" / "+std::to_string(risk.length)+
            "    Errors "+std::to_string(risk.mistakes),13,evergreen,1);
    } else if(shift.job!=Action::Count) {
        const auto job=g.activeWorkAssignment();
        const bool passage=shift.job==Action::Repair && job!=installationJob && g.renovationDistrict(g.calendarDay())>=0;
        const auto title=job>=originalServiceJobs ? g.assignmentTitle(job,g.dailyPlan(g.calendarDay())) :
            passage ? "Passage renovation" : shift.showerMaintenance ? "Service shower stalls" : info(shift.job).label;
        label(x,y+95,title,18,dark,1);
        if(shift.stage==ShiftStage::Departing || shift.stage==ShiftStage::Returning || shift.waitingForDoctor) {
            const std::string status=shift.waitingForDoctor ? visitStatus(g.visit().stage) :
                shift.stage==ShiftStage::Departing ? "Walking to the "+std::string(jobInfo(shift.job).room)+"." : "Walking back to the cell.";
            label(x,y+130,status,15,faded);
        } else {
        float yy=y+126;
        for(auto& l:wrap(workPrompt(shift),17,w,2)) {label(x,yy,l,17,dark,2);yy+=24;}
        if(shift.round<3) {
            const auto opts=workOptions(shift);
            for(int i=0;i<3;++i) button({x,yy+12+i*47,w,39},opts[i],Command::WorkInput,i,false,true);
        }
        label(x,y+360,"Batch "+std::to_string(shift.round)+" / 3    Corrections "+std::to_string(shift.errors),14,faded,1);
        if(g.balanced()) {
            const std::string status=shift.lastResult<0 ? "Correction / " : "";
            label(x,y+384,status+"Accepted work "+std::to_string(completedWorkUnits(shift))+" / "+std::to_string(unitsPerBatch(shift.job)*3),
                13,shift.lastResult<0 ? reddish : evergreen,1);
        }
        }
        if(g.communal()) lootOptions(g,x,y+407,w);
        else if(const int loot=g.workLoot();loot>=0)
            button({x,y+412,w,31},std::string("Risk taking ")+tradeItems[loot].name,Command::TheftStart,0,false,true);
    } else {
        constexpr const char* section[]={"Meals","Body","Room","Leisure","Social","Work"};
        const float tile=(w-10)/3;
        for(int i=0;i<6;++i) {
            button({x+(i%3)*(tile+5),y+77+(i/3)*32.f,tile,28},section[i],Command::Tab,i,ui.group==i,true);
        }
        std::vector<Action> list;
        for(unsigned i=0;i<actions.size();++i) {
            const auto a=static_cast<Action>(i);
            if(int(info(a).group)!=ui.group || !g.catalogueShows(a)) continue;
            list.push_back(a);
        }
        constexpr int perPage=5;
        const int pages=std::max(1,(int(list.size())+perPage-1)/perPage);
        const int page=std::clamp(ui.activityPage,0,pages-1);
        std::string heading=ui.group==0 && g.communal() ? "Packed food is in Pantry" : ui.group==0 ? std::to_string(g.mealsAvailable())+" free meal portions today" :
            ui.group==5 && g.communal() ? "Book shifts in the evening timetable" :
            ui.group==5 ? (g.enterprise() ? std::to_string(g.shiftsLeft())+(g.shiftsLeft()==1 ? " shift left today" : " shifts left today") : g.expanded() && g.workedToday() ? "Daily shift used. Resets at midnight." :
                list.empty() ? "Assignments open at Settled routine." : "Choose your shift for today") :
            g.progressive() ? std::string(progressName(g.progressLevel())) : "Available activities";
        if(g.confined()) label(x,y+163,"Holding booth until "+timestamp(g.confinementEnd(),g.minuteSteps()),12,reddish,1);
        else label(x,y+163,heading,13,faded,1);
        const float row=std::min(46.f,(r.h-360.f)/5.f);
        for(int i=0;i<perPage && page*perPage+i<int(list.size());++i) {
            const auto a=list[page*perPage+i];
            Rect b{x,y+175+i*row,w,row-3};
            const bool hot=bind(b,Command::Action,int(a));
            rect(b,hot ? soft : white);
            rect({b.x,b.y,3,b.h},g.current().request.action==a ? reddish : outline);
            const bool available=g.unavailable(a).empty();
            const auto access=g.renovations() ? g.activityAccess(a) : std::string();
            if(isJob(a) && access.empty()) {
                const auto& job=jobInfo(a);
                auto offer="Up to "+std::to_string(job.rate*3)+" cr + "+properties[job.reward].name;
                label(b.x+12,b.y+b.h-5,offer,11,faded);
            }
            const auto supply=g.progressive() ? activitySupply(a) : Supply::None;
            const auto effects=g.activityEffects(a);
            if(g.enterprise() && isJob(a) && !access.empty())
                label(b.x+12,b.y+b.h-5,access,11,reddish);
            else if(!access.empty()) {
                const auto item=activityProperty(a);
                const auto upgrade=activityUpgrade(a);
                const auto requirement=item>=0 ? properties[item].name : upgrade!=CellUpgrade::None ? cellUpgrades[int(upgrade)].name : "Timed unlock";
                label(b.x+12,b.y+b.h-5,std::string("Requires ")+requirement,11,reddish);
            } else if(supply!=Supply::None)
                label(b.x+12,b.y+b.h-5,supplies[int(supply)].name,11,faded);
            else if(!effects.empty()) label(b.x+12,b.y+b.h-5,effects,11,faded);
            label(b.x+12,b.y+b.h*.5f+((isJob(a) || supply!=Supply::None || !access.empty() || !effects.empty()) ? -1 : 5),info(a).label,15,available ? dark : faded,1);
            const auto minutes=g.duration(a)/g.minuteSteps();
            std::string duration=minutes>=60 ? std::to_string(minutes/60)+"h "+std::to_string(minutes%60)+"m" : std::to_string(minutes)+"m";
            label(b.x+b.w-10-measure(duration,12),b.y+b.h*.5f+4,duration,12,faded);
        }
        if(pages>1) {
            const float nav=y+180+5*row;
            button({x,nav,55,26},"Prev",Command::Page,-1,false,true);
            label(x+68,nav+17,std::to_string(page+1)+" / "+std::to_string(pages),12,faded);
            button({x+w-55,nav,55,26},"Next",Command::Page,1,false,true);
        }
    }
    const float foot=r.y+r.h-143;
    rule(x,foot,w,outline);
    const auto& task=g.current();
    if(task.request.id) {
        label(x,foot+21,info(task.request.action).label,13,dark,1);
        const auto left=std::max<Tick>(0,task.duration-task.elapsed);
        const auto fixture=g.choreography() ? stationFor(task.request.action).fixture : Fixture::None;
        if(fixture!=Fixture::None)
            label(x,foot+40,task.next<task.route.size() ? "Walking to the activity" : careBeat(task.request.action,g.visual().care.progress),12,faded);
        else if(g.progressive() && routine(task.request.action).site!=Site::None && task.next<task.route.size())
            label(x,foot+40,"Walking to the "+std::string(siteName(routine(task.request.action).site)),12,faded);
        else label(x,foot+40,std::to_string((left+g.minuteSteps()-1)/g.minuteSteps())+" min remaining",12,faded);
        const bool work=isJob(task.request.action);
        const float stopWidth=work ? 113.f : 70.f;
        button({x+w-stopWidth,foot+9,stopWidth,27},work ? "End shift early" : "Stop",Command::Stop,0,false,true);
        rect({x,foot+46,w,3},outline);
        rect({x,foot+46,w*saturate(float(task.elapsed)/std::max<Tick>(1,task.duration)),3},evergreen);
    } else if(g.visit().stage==Stage::Idle)
        label(x,foot+31,g.escapeRoute()>=0 ? "Escape attempt in progress." :
            shift.job!=Action::Count ? "Shift closed." : "Ready for the next activity.",13,faded);
    const float half=(w-6)*.5f;
    if(g.canReadMedicalReport()) {
        const auto condition=g.medicalCondition();
        const std::string health=g.operations() ? std::string(condition) : "Health "+std::to_string(std::max(1,g.health()/100))+"% / "+std::string(condition);
        const bool canCall=g.escapeRoute()<0 && g.visit().stage==Stage::Idle;
        rect({x,foot+53,half,40},soft);
        const auto status=g.visit().stage==Stage::Approaching ? "Staff on the way" :
            g.visit().stage==Stage::Assessment ? "Assessment underway" :
            g.visit().stage==Stage::Treatment ? "Care underway" : "Current condition";
        label(x+6,foot+68,status,11,faded,1);
        label(x+6,foot+84,health,12,condition=="Stable" ? evergreen : reddish,1);
        button({x+half+6,foot+56,half,34},"Health report",Command::HealthReport,0,ui.panel==Panel::Health,true);
        if(canCall) {
            const float third=(w-12)/3;
            button({x,foot+102,third,28},g.atWork() ? "Emergency" : "Call again",Command::Action,int(Action::Medical),false,true,true);
            if(g.incidentOpen()) button({x+third+6,foot+102,third,28},"File report",Command::FileIncident,0,false,true);
            button({x+2*(third+6),foot+102,third,28},"Event log",Command::Log,0,ui.panel==Panel::Log,true);
            return;
        }
    } else if(g.escapeRoute()<0 && g.visit().stage==Stage::Idle) {
        button({x,foot+59,w,34},g.expanded() && g.atWork() ? "Call Emergency Doctor" : "Call Medical Staff",Command::Action,int(Action::Medical),false,true,true);
    }
    if(g.incidentOpen()) button({x,foot+102,half,28},"File incident report",Command::FileIncident,0,false,true);
    button({x+half+6,foot+102,half,28},"Event log",Command::Log,0,ui.panel==Panel::Log,true);
}
void Interface::notes(const Game& game,const Screen&,Rect room) {
    const float y=room.y+room.h;
    const Rect b{room.x,y+13,room.w,85};
    rect(b,coal); border(b,line);
    const auto& sub=game.subtitle();
    const bool speaks=!sub.words.empty() && (game.tick()<sub.expires || game.phase()==Phase::Released);
    const auto speaker=speaks ? sub.speaker : std::string("Eli");
    point(b.x+35,b.y+41,19,ink(0x3a5146));
    label(b.x+29,b.y+47,std::string(1,speaker.empty() ? '?' : speaker[0]),18,pale,2);
    label(b.x+65,b.y+24,speaks ? (speaker=="Eli" ? "ELI MERCER" : speaker=="Doctor" ? "DOCTOR" : speaker) : "ROOM",10,gold,1);
    const auto text=speaks ? sub.words : game.roomDescription();
    const auto lines=wrap(text,16,b.w-82,3);
    for(std::size_t i=0;i<std::min<std::size_t>(lines.size(),3);++i)
        label(b.x+65,b.y+44+18*i,lines[i],16,pale,3);
}
void Interface::planBoard(const Game& g,const Screen& ui,Rect b) {
    const auto& p=g.plan();
    const float x=b.x+23,w=b.w-46,top=b.y+76,third=(w-12)/3,half=(w-8)/2;
    const bool storageOnly=ui.panel==Panel::TeamLocker;
    const int page=storageOnly ? 2 : ui.planTab,k=ui.planKit;
    auto roster=g.teamRoster();
    const int pos=std::clamp(ui.planPerson,0,int(roster.size())-1),id=roster[pos];
    auto name=[&](int who){return who==eliSlot ? std::string("Eli") : g.personName(who);};
    auto send=[&](Rect area,const std::string& title,PlanAction action,int actor,int item,bool allowed=true,bool selected=false) {
        if(g.field().enabled && (action==PlanAction::Deposit || action==PlanAction::Request || action==PlanAction::Take || action==PlanAction::Assign || action==PlanAction::Return)) allowed=allowed && g.field().ledgerOpen;
        if(allowed) button(area,title,Command::PlanOrder,planCode(action,actor,item),selected,true);
        else {round(area,6,ink(0xe4d7be));label(area.x+9,area.y+area.h*.5f+4,title,12,faded,1);}
    };
    if(!storageOnly) {
        const int count=g.prisonMap().enabled ? 5 : 3;
        const float width=(w-6*(count-1))/count;
        for(int i=0;i<count;++i)
            button({x+i*(width+6),top,width,30},std::array{"Operation","Crew orders","Team locker","People notes","Explored map"}[i],Command::PlanTab,i,page==i,true);
        if(page==3) {profileBoard(g,ui,b);return;}
        if(page==4) {prisonSketchBoard(g,ui,b);return;}
    }
    float y=top+(storageOnly ? 0 : 43);
    const bool boss=p.leader<0;
    const auto& m=p.members[id];
    if(page==0) {
        illustratedCard({x,y,w,93},ink(0xe9d8ab));
        point(x+15,y+12,4,reddish);point(x+w-15,y+12,4,reddish);
        label(x+15,y+36,p.kind==0 ? "Get beyond the wall" : p.kind==1 ? "Bring stock back to the wing" : "Recover the treasury purse",23,dark,2);
        label(x+15,y+61,"Leader / "+(boss ? std::string("Eli") : name(p.leader))+"     Reinforcements / "+std::to_string(g.field().enabled ? g.field().heat : p.runs),14,evergreen,1);
        label(x+15,y+80,boss && roster.size()==1 ? "Solo / Invite residents through conversation for a group bid" : "Eli's assignment / "+std::string(roles[p.members[eliSlot].role]),12,faded);
        if(w>560) {
            const float ox=x+w-118,oy=y+19;
            polygon({{ox+3,oy+3},{ox+96,oy-2},{ox+100,oy+59},{ox+4,oy+62}},ink(0x958566));
            polygon({{ox,oy},{ox+94,oy-4},{ox+96,oy+56},{ox+2,oy+60}},ink(0xffeac1));
            for(int i=0;i<5;++i) rule(ox+6,oy+9+i*10,83,ink(0xcabea4,.65f));
            for(int i=0;i<10;++i) point(ox+9+i*6,oy+40-6*std::sin(i*.72f),1.6f,reddish);
            if(p.kind==2) {
                round({ox+56,oy+10,31,28},5,evergreen);point(ox+72,oy+24,8,paper);point(ox+72,oy+24,4,evergreen);
            } else if(p.kind==1) {
                rect({ox+54,oy+15,33,22},evergreen);for(int i=0;i<5;++i) round({ox+51+i*8,oy+10,8,10},2,i%2 ? paper : reddish);
                rect({ox+59,oy+23,13,10},paper);
            } else {
                rect({ox+60,oy+9,20,29},evergreen);rect({ox+63,oy+12,14,26},paper);point(ox+74,oy+25,2,evergreen);
            }
            point(ox+47,oy-1,4,reddish);
        }
        y+=108;
        for(int i=0;i<3;++i) send({x+i*(third+6),y,third,29},planTargets[i],PlanAction::Target,eliSlot,i,boss,p.kind==i);
        y+=37;
        for(int i=0;i<3;++i) send({x+i*(third+6),y,third,29},escapeNames[i],PlanAction::Method,eliSlot,i,boss,p.method==i);
        y+=39;
        if(p.kind==2) {
            send({x,y,half,29},"Blue office seal",PlanAction::Entry,eliSlot,0,boss,!p.loud);
            send({x+half+8,y,half,29},"Alarm tile / loud entry",PlanAction::Entry,eliSlot,1,boss,p.loud);
            y+=36;
        }
        if(g.field().enabled) {
            if(g.field().payout) button({x,y,half,30},"Divide pending haul",Command::FieldOpen,3*64);
            else if(g.surveyBarrier().empty()) button({x,y,half,30},"Explore the grounds",Command::FieldDo,fieldCode(FieldAction::Survey));
            button({x+half+8,y,half,30},"Field notebook",Command::FieldOpen,4*64);
            y+=37;
        }
        auto why=g.escapeBarrier();if(why.empty()) why=g.planBarrier();
        if(why.empty()) button({x,y,w,36},"Launch "+std::string(planTargets[p.kind]),Command::PlanLaunch,0,false,true,true);
        else for(const auto& line:wrap(why,14,w)) {label(x,y+17,line,14,reddish,1);y+=18;}
    } else {
        illustratedCard({x,y,w,52},ink(0xd1dfc8));
        button({x+8,y+10,40,29},"<",Command::PlanPerson,(pos+int(roster.size())-1)%roster.size(),false,true);
        label(x+61,y+32,name(id)+(id==p.leader || (id==eliSlot && boss) ? "  /  Leader" : "  /  Crew"),18,dark,2);
        button({x+w-48,y+10,40,29},">",Command::PlanPerson,(pos+1)%roster.size(),false,true);
        y+=66;
        if(page==1) {
            if(g.field().enabled) {
                button({x,y,w,28},id==eliSlot ? "Attendance and promised shares" : (g.field().members[id].briefed==g.field().revision ? "Briefed" : "Needs briefing")+std::string(" / Attendance and shares"),
                       Command::FieldOpen,4*64+id);
                y+=35;
            }
            label(x,y+15,"Assignment / "+std::string(roles[m.role]),15,evergreen,1);y+=26;
            for(int i=0;i<int(roles.size());++i) send({x+(i%3)*(third+6),y+(i/3)*34.f,third,29},roles[i],PlanAction::Duty,id,i,boss && id!=eliSlot,m.role==i);
            y+=86;
            std::string report=m.update.empty() ? (id==eliSlot ? "Eli controls the amber figure. Invite residents through conversation to give them assignments here." : "Waiting for instructions.") : m.update;
            for(auto& line:wrap(report,15,w,3)) {label(x,y,line,15,dark,3);y+=20;}
            y+=10;
            std::string kit;for(int i=0;i<kitCount;++i) if(m.kit[i]) kit+=(kit.empty() ? "" : ", ")+std::string(kitNames[i])+" x"+std::to_string(m.kit[i]);
            for(auto& line:wrap("Assigned kit / "+(kit.empty() ? "Nothing issued" : kit),13,w)) {label(x,y,line,13,faded);y+=17;}
        } else {
            if(g.field().enabled) {
                if(g.storageEnabled()) {
                    button({x,y,w,28},"Move items",Command::Inventory,int(StorageSite::Team),false,true);
                    y+=34;
                }
                if(g.field().ledgerOpen) {
                    float col=(2*third-6)/4;
                    for(int i=0;i<4;++i) button({x+i*(col+4),y,col,28},std::array{"Store 1","Store 5","Take 1","Take 5"}[i],
                        Command::FieldDo,fieldCode(i<2 ? FieldAction::CashIn : FieldAction::CashOut,eliSlot,i%2 ? 5 : 1));
                } else if(g.field().visitDay!=g.calendarDay()) button({x,y,2*third+6,28},"Open today's transfer ledger",Command::FieldDo,fieldCode(FieldAction::Ledger,eliSlot,1));
                else label(x,y+19,"Today's ledger is signed",14,faded);
                label(x+2*third+15,y+18,"Fund / "+std::to_string(g.field().fund)+" cr",14,evergreen,1);y+=35;
                button({x,y,w,26},"Manage field finds",Command::FieldOpen,5*64);y+=34;
            }
            button({x,y,43,29},"<",Command::PlanKit,(k+kitCount-1)%kitCount,false,true);
            label(x+56,y+21,kitNames[k],18,dark,2);
            button({x+w-43,y,43,29},">",Command::PlanKit,(k+1)%kitCount,false,true);
            y+=44;
            label(x,y,"Eli carries "+std::to_string(g.carriedKit(k))+"     Shared "+std::to_string(p.shared[k])+"     Assigned to "+name(id)+" "+std::to_string(m.kit[k]),14,dark,1);
            y+=15;
            send({x,y,half,30},"Deposit one",PlanAction::Deposit,id,k,g.carriedKit(k)>0);
            send({x+half+8,y,half,30},boss ? "Withdraw one" : "Ask leader for one",PlanAction::Request,id,k,p.shared[k]>0);
            y+=37;
            send({x,y,half,30},"Issue to "+name(id),PlanAction::Assign,id,k,boss && p.shared[k]>0);
            send({x+half+8,y,half,30},"Return assigned kit",PlanAction::Return,id,k,boss && m.kit[k]>0);
            y+=37;
            if(!boss) send({x,y,w,29},"Risk taking one without approval",PlanAction::Take,id,k,p.shared[k]>0);
            if(boss && id!=eliSlot) send({x,y,w,29},"Ask for "+std::string(kitNames[k]),PlanAction::Commission,id,k);
        }
    }
    float base=b.y+b.h-62;
    rule(x,base-10,w,outline);
    const std::string note=p.notice.empty() ? "Fog lifts around the crew. Explored rooms stay on the map. Guards are visible only in sight." : p.notice;
    for(auto& line:wrap(note,13,w,3)) {label(x,base+8,line,13,dark,3);base+=16;}
}

void Interface::fieldPanel(const Game& g,const Screen& ui,Rect b) {
    using F=FieldAction;
    const auto& f=g.field();const auto& p=g.plan();
    const float x=b.x+22,w=b.w-44,half=(w-8)/2;
    float y=b.y+76;
    const auto roster=g.teamRoster();
    auto name=[&](int id){return id==teamSlot ? std::string("Team locker") : id==eliSlot ? std::string("Eli") : g.personName(id);};
    auto caption=[&](std::string text,Ink color=dark) {for(const auto& line:wrap(text,14,w-6)) {label(x+3,y+14,line,14,color);y+=18;}y+=4;};
    auto row=[&](std::string title,FieldAction action,int id,int item=0,bool enabled=true) {
        if(enabled) button({x,y,w,29},title,Command::FieldDo,fieldCode(action,id,item),false,true);
        else label(x+5,y+19,title,13,faded,1);
        y+=34;
    };
    auto select=[&](int pos,int count,std::string title,Command cmd) {
        illustratedCard({x,y,w,39},ink(0xe8d7b3));
        if(count>1) {button({x+4,y+4,37,29},"<",cmd,(pos+count-1)%count);button({x+w-41,y+4,37,29},">",cmd,(pos+1)%count);}
        label(x+48,y+25,title,16,dark,1);y+=47;
    };
    auto pair=[&](std::string a,F left,int id,int av,std::string z,F right,int zv) {
        button({x,y,half,28},a,Command::FieldDo,fieldCode(left,id,av));
        button({x+half+8,y,half,28},z,Command::FieldDo,fieldCode(right,id,zv));y+=33;
    };
    const int actor=ui.fieldActor;
    if(ui.fieldPage==0) {
        const float top=y;
        illustratedCard({x,y,w,113},ink(0xb4cbc0));
        std::vector<int> seats{eliSlot};seats.insert(seats.end(),f.present.begin(),f.present.end());
        const int idx=ui.fieldIndex%int(seats.size()),focus=seats[idx];
        const int first=idx/5*5;
        for(int n=first;n<std::min(first+5,int(seats.size()));++n) {
            const int shown=std::min(5,int(seats.size())-first);
            const float seatSpan=std::min(106.f,w/(shown+1));
            float left=x+w*.5f+(n-first-(shown-1)*.5f)*seatSpan;
            const float arrival=ui.reduced ? 1 : smooth(std::clamp(std::chrono::duration<float>(std::chrono::steady_clock::now()-panelAt_).count()/.42f,0.f,1.f));
            left+=(1-arrival)*(n%2 ? -22.f : 22.f);
            float settle=ui.reduced ? 0 : 6*std::sin(uiSeconds_*2+n)*.35f;
            portrait(left,top+91+settle,.47f,seats[n]==eliSlot ? -1 : seats[n],false,ui.reduced,&g);
            label(left-18,top+106,name(seats[n]),11,dark,1);
        }
        y+=123;
        select(idx,int(seats.size()),name(focus)+(focus==eliSlot ? " / Chair" : " / At the table"),Command::FieldIndex);
        caption(std::to_string(f.present.size())+" of "+std::to_string(roster.size()-1)+" teammates answered. "+(f.surveyDraft ? "Survey" : planTargets[p.kind])+" / "+escapeNames[p.method]+".",evergreen);
        if(!f.present.empty()) row("Read out the operation, duties and shares",F::Brief,eliSlot);
        button({x,y,half,29},"Review attendance and cuts",Command::FieldOpen,4*64+focus);
        if(focus!=eliSlot) button({x+half+8,y,half,29},"Speak to "+name(focus),Command::FieldOpen,64+focus);
        y+=37;caption(focus!=eliSlot && !p.members[focus].update.empty() ? p.members[focus].update : f.said);
    } else if(ui.fieldPage==1) {
        const bool officer=g.isWarden(actor);
        illustratedCard({x,y,w,77},ink(officer ? 0xb5c5bc : 0xe4c89f));
        portrait(x+49,y+62,.36f,actor,false,ui.reduced,&g);
        label(x+93,y+34,g.personName(actor),23,dark,2);
        label(x+94,y+57,officer ? "Duty desk" : "Crew conversation",13,evergreen,1);y+=89;
        pair("Ask about a room check",F::Ask,actor,0,"Ask about patrol colours",F::Ask,1);
        pair("Offer 3 cr / room check",F::Ask,actor,2,"Offer 3 cr / patrol colours",F::Ask,3);
        if(!officer) {
            row("Ask about their own room check",F::Ask,actor,4);
            row("Swap news and brief them",F::Brief,actor);
            if(p.leader<0) row("Dismiss from the crew",F::Dismiss,actor);
        }
        if(g.fieldPackingAvailable(actor)) {button({x,y,w,28},"View their expedition inventory",Command::GalleryInventory,actor);y+=34;}
        if(f.meeting) {button({x,y,w,28},"Back to the group",Command::FieldOpen,0);y+=34;}
        caption(ui.fieldReply.empty() ? "They wait to hear what you want to ask." : ui.fieldReply);
    } else if(ui.fieldPage==2) {
        auto options=g.giftOptions(actor);
        if(options.empty()) caption("Eli has no spare gifts here.");
        else {
            int idx=ui.fieldIndex%int(options.size()),item=options[idx],ng=int(Goods::Count);
            select(idx,int(options.size()),g.personName(actor)+" / gift "+std::to_string(idx+1)+" of "+std::to_string(options.size()),Command::FieldIndex);
            illustratedCard({x,y,w,84},ink(0xe8d6b8));
            if(item>=ng && item<ng+garmentCount) inventoryIcon({x+12,y+12,62,60},2,item-ng);
            else icon(x+21,y+22,38,evergreen,item%6);
            for(const auto& line:wrap(g.giftLabel(item),15,w-99)) {label(x+91,y+33,line,15,dark,1);y+=17;}
            y+=81;row("Offer this gift",F::Gift,actor,item);
        }
        if(!ui.fieldReply.empty()) caption(ui.fieldReply);
    } else if(ui.fieldPage==3) {
        std::vector<int> contents,recipients{teamSlot,eliSlot};
        for(int n=0;n<=cashFind;++n) if(f.haul[n]) contents.push_back(n);
        for(int n=0;n<inmateCount;++n) if(f.members[n].tripGeneration) recipients.push_back(n);
        if(contents.empty()) {caption("The satchel is empty.");return;}
        int index=ui.fieldIndex%int(contents.size()),item=contents[index],ri=ui.fieldRecipient%int(recipients.size()),who=recipients[ri];
        select(index,int(contents.size()),std::string(findNames[item])+" / "+std::to_string(f.haul[item])+" remaining",Command::FieldIndex);
        select(ri,int(recipients.size()),"To "+name(who),Command::FieldRecipient);
        int weight=who==teamSlot ? f.reserveWeight : f.members[who].weight;
        caption("Promised to "+name(who)+" / "+std::to_string(weight)+" of "+std::to_string(g.shareWeight())+" shares.",evergreen);
        row("Give one to "+name(who),F::Pay,who,item);
        row("Divide everything remaining by the promised shares",F::Honor,eliSlot);
    } else if(ui.fieldPage==4) {
        int base=int(std::find(roster.begin(),roster.end(),actor)-roster.begin());
        int pos=(std::min(base,int(roster.size())-1)+ui.fieldIndex)%int(roster.size()),id=roster[pos];
        const auto& m=f.members[id];const auto& map=f.maps[0];
        illustratedCard({x,y,w,72},ink(0xe4cf9f));
        if(!map.chart.empty()) {
            float scale=std::min(122.f/map.width,60.f/map.height);
            for(int n=0;n<int(map.floor.size());++n) if(map.chart[n] && map.floor[n]!='#')
                rect({x+10+n%map.width*scale,y+7+n/map.width*scale,scale,scale},map.pins[n] ? reddish : evergreen);
        } else icon(x+35,y+17,39,evergreen,0);
        label(x+149,y+29,"Grounds / field notes",20,dark,2);
        label(x+149,y+52,std::to_string(std::ranges::count(map.pins,1))+" pins / revision "+std::to_string(f.revision),13,evergreen);
        y+=81;
        std::string missing;for(int member:roster) if(member!=eliSlot && f.members[member].briefed!=f.revision)
            missing+=(missing.empty() ? "" : ", ")+name(member);
        if(!missing.empty()) caption("Still to brief / "+missing,reddish);
        select(ui.fieldIndex%int(roster.size()),int(roster.size()),name(id)+" / "+(id==eliSlot ? "Planner" : m.briefed==f.revision ? "Briefed" : "Needs briefing"),Command::FieldIndex);
        if(p.leader<0) {
            pair(f.surveyDraft ? "Survey (selected)" : "Plan a survey",F::Agenda,eliSlot,1,f.surveyDraft ? "Plan a final operation" : "Final (selected)",F::Agenda,0);
            if(id!=eliSlot) row(m.invited ? "Attending / Switch to staying behind" : "Staying behind / Invite along",F::Attend,id,!m.invited);
            pair("Fewer shares / "+std::to_string(m.weight),F::Cut,id,std::max(0,m.weight-1),"More shares / "+std::to_string(m.weight),F::Cut,std::min(9,m.weight+1));
            pair("Less to locker / "+std::to_string(f.reserveWeight),F::ReserveCut,eliSlot,std::max(0,f.reserveWeight-1),"More to locker / "+std::to_string(f.reserveWeight),F::ReserveCut,std::min(9,f.reserveWeight+1));
            if(id!=eliSlot) pair("Request check information",F::Dispatch,id,0,"Request patrol information",F::Dispatch,1);
        } else caption("Leader / "+name(p.leader)+". "+name(id)+" has "+std::to_string(m.weight)+" shares.");
        if(f.meeting) {button({x,y,w,28},"Back to group conversation",Command::FieldOpen,0);y+=33;}
        if(!f.report.empty()) caption(f.report,evergreen);
        else caption(id!=eliSlot && m.errand>=0 ? "Information requested. Brief them in person so they can start." : "A pin keeps the ground you have seen. Speak to each teammate after changing the draft.",faded);
    } else {
        const int k=ui.fieldIndex%(cashFind-4);
        select(k,cashFind-4,findNames[k+4],Command::FieldIndex);
        caption(std::array{"A loose brass button with a star pressed into it.","Four chalk stubs wrapped in old newsprint.","A postcard from a seaside town. The back is blank.","A pocket guide to the night sky.","A bright patch for a worn cuff.","A single hand-carved chess piece.","A paper star folded from a tram ticket.","A well-thumbed collection of riddles."}[k]);
        caption("Eli carries "+std::to_string(f.collectibles[k])+" / In the team locker "+std::to_string(f.reserve[k]),evergreen);
        row("Use one",F::Use,eliSlot,k,f.collectibles[k]>0);
        if(f.ledgerOpen) pair("Deposit one",F::CollectibleIn,eliSlot,k,"Request one",F::CollectibleOut,k);
        caption("You can also offer these to someone in person.",faded);
    }
}

void Interface::arcadePanel(const Game& g,const Screen& ui,Rect r) {
    const auto& e=g.encounters();
    const float pad=22;
    rect(r,ink(0x252e39,.97f));
    if(e.duel>=0) {
        const float w=std::min(668.f,r.w-54),h=std::min(480.f,r.h-24);
        Rect b{r.x+(r.w-w)*.5f,r.y+(r.h-h)*.5f,w,h};
        illustratedCard(b,paper,16);
        const bool livePatrol=e.maze && g.field().clock.enabled;
        label(b.x+pad,b.y+40,livePatrol ? "Patrol encounter" : "Round "+std::to_string(e.round+1),28,dark,2);
        if(livePatrol) {
            const float track=w*.38f;
            const auto remaining=std::clamp(float(g.field().clock.opponentAt-g.tick())/48.f,0.f,1.f);
            round({b.x+pad,b.y+51,track,5},2,outline);
            round({b.x+pad,b.y+51,track*(1-remaining),5},2,reddish);
            label(b.x+pad,b.y+73,"Next patrol move",12,faded,1);
        }
        label(b.x+w*.58f,b.y+39,g.personName(e.duel),17,evergreen,1);
        if(shownRound_!=e.round) {shownRound_=e.round;roundTime_=uiSeconds_;}
        const float beat=ui.reduced || !e.round ? 0.f : std::sin(pi*std::clamp((uiSeconds_-roundTime_)/.38f,0.f,1.f));
        const float ground=b.y+180;
        portrait(b.x+w*.29f+beat*18,ground-5*beat,.70f,-1,false,ui.reduced);
        portrait(b.x+w*.71f+beat*9,ground,.70f,e.duel,true,ui.reduced,&g);
        rule(b.x+pad,ground+8,w-pad*2,outline);
        label(b.x+w*.58f,ground+30,e.rivalHP<5 ? "Opponent is faltering" : e.rivalHP<10 ? "Opponent is winded" : "Opponent is steady",14,evergreen,1);
        label(b.x+pad,ground+30,g.health()>6100 ? "Eli is steady" : g.health()>2800 ? "Eli is hurting" : "Eli can barely stand",14,reddish,1);
        float y=ground+54;
        for(auto& line:wrap(e.line,14,w-2*pad)) {label(b.x+pad,y,line,14,dark);y+=17;}
        y+=6;
        int slot=0;
        auto move=[&](std::string title,int n) {
            float col=(w-2*pad-10)/3;
            button({b.x+pad+(slot%3)*(col+5),y+34*(slot/3),col,30},title,Command::Encounter,encounterCode(EncounterAction::Round,n),false,true);
            ++slot;
        };
        move("Strike",0);move("Brace",1);if(e.strength>=6) move("Combination",2);
        if(e.strength>=12) move("Counter",9);
        if(e.strength>=20) move("Guarded strike",10);
        for(int i=0;i<5;++i) if(g.combatGear(i) && (i<3 || g.combatGear(5)))
            move(std::string(arenaGear[i].name)+(i>=3 ? " ("+std::to_string(g.combatGear(5))+")" : ""),i+4);
        move(e.maze ? "Surrender" : "Step away",3);
        return;
    }
    if(g.field().clock.motion.enabled) {galleryPanel(g,ui,r);return;}
    const int mw=g.mapWidth(),mh=g.mapHeight();const auto& plan=g.plan();
    const auto& book=g.field();const bool local=book.enabled && !ui.mapWide;
    const int cols=local ? std::min(25,mw) : mw,rows=local ? std::min(19,mh) : mh;
    const int left=std::clamp(e.cell%mw-cols/2,0,mw-cols),top=std::clamp(e.cell/mw-rows/2,0,mh-rows);
    auto inFrame=[&](int cell){return cell%mw>=left && cell%mw<left+cols && cell/mw>=top && cell/mw<top+rows;};
    const float side=std::min({(r.w-290.f)/cols,(r.h-110.f)/rows,43.f});
    const float ox=r.x+pad,oy=r.y+74,rail=ox+side*cols+22,width=r.x+r.w-rail-pad;
    label(ox,r.y+45,book.survey ? (plan.kind==0 ? "Grounds survey" : plan.kind==1 ? "Shop gallery survey" : "Vault gallery survey") : plan.live ? planTargets[plan.kind] : "The night circuit",31,pale,2);
    label(rail,r.y+45,escapeNames[g.escapeRoute()],20,gold,1);
    illustratedCard({ox-5,oy-5,side*cols+10,side*rows+10},ink(0xd4b487),7);
    for(int cell=0;cell<mw*mh;++cell) {
        if(!inFrame(cell)) continue;
        char tile=g.mazeTile(cell);
        if(book.enabled && !plan.visible[cell]) tile=book.maps[plan.kind].floor[cell];
        Rect box{ox+(cell%mw-left)*side,oy+(cell/mw-top)*side,side,side};
        if(plan.live && !plan.seen[cell]) {rect(box,ink(0x202933));continue;}
        const float x=box.x+side/2,y=box.y+side/2;
        if(tile=='#') {
            const unsigned sectorColor=std::array{0x596f74,0x6b687d,0x6a765e,0x786b5d}[(cell%mw>=mw/2)+2*(cell/mw>=mh/2)];
            round({box.x+.7f,box.y+1,side-1.4f,side-1.3f},std::min(4.f,side*.20f),ink(book.enabled ? sectorColor : 0x526d74));
            rule(box.x+4,box.y+3,side-8,ink(0x91a9a0,.65f));continue;
        }
        rect(box,(cell+cell/mw)%2 ? ink(0x343e4a) : ink(0x384350));
        if(book.enabled && side>14 && (cell*13+cell/mw)%11==0) {
            rule(box.x+side*.12f,box.y+side*.82f,side*.19f,ink(0x647078,.55f));
            point(box.x+side*.73f,box.y+side*.24f,1,ink(0x859089,.55f));
        }
        if(book.enabled && cell==mw+1) {
            round({x-side*.28f,y-side*.34f,side*.56f,side*.68f},3,ink(0x81bea9));rect({x-side*.14f,y-side*.15f,side*.28f,side*.49f},dark);
        } else if(book.enabled && tile>='a' && tile<='a'+cashFind && !book.maps[plan.kind].spent[cell]) {
            float lift=ui.reduced ? 0 : side*.04f*std::sin(uiSeconds_*2.7f+cell);
            polygon({{x,y-side*.25f+lift},{x+side*.25f,y+lift},{x,y+side*.22f+lift},{x-side*.25f,y+lift}},ink(0xe6b778));
            point(x,y+lift,side*.07f,pale);
        } else if(book.enabled && (tile=='B' || tile=='P' || tile=='L')) {
            round({x-side*.32f,y-side*.23f,side*.64f,side*.46f},3,ink(0x81aeb0));label(x-side*.13f,y+side*.12f,std::string(1,tile),std::min(14.f,side*.5f),dark,1);
        } else if(tile>='1' && tile<='3' && !(e.seals&(1<<(tile-'1')))) {
            point(x,y,side*.29f,ink(0x292d38));point(x,y,side*.23f,gold);label(x-4,y+4,std::string(1,tile),12,dark,1);
        } else if(tile=='X' || tile=='~' || tile=='C' || tile=='!' || tile=='@' || tile=='%' || tile=='$') {
            if(tile=='X') {
                round({x-side*.28f,y-side*.35f,side*.56f,side*.72f},3,e.seals==7 ? ink(0xb6dc8f) : ink(0x89b39f));
                label(x-5,y+5,"X",15,dark,1);
            } else if(tile=='C') {
                round({x-side*.27f,y-side*.19f,side*.40f,side*.26f},2,ink(0xafc2bb));
                polygon({{x+side*.10f,y-side*.08f},{x+side*.29f,y-side*.22f},{x+side*.29f,y+side*.10f}},gold);
                rect({x-side*.09f,y+side*.06f,side*.08f,side*.17f},pale);
                point(x-side*.16f,y-side*.09f,2,ink(0xdf795b));
            } else if(tile=='~') {
                for(int j=0;j<3;++j) {
                    float left=x-side*.34f+side*.23f*j;
                    polygon({{left,y+side*.19f},{left+side*.10f,y-side*.22f},{left+side*.19f,y+side*.19f}},ink(0xd89478));
                }
            } else {
                point(x,y,side*.26f,e.turn%3==0 ? muted : ink(0xe38568));
                label(x-3,y+4,std::string(1,tile),std::min(14.f,side*.65f),dark,1);
            }
        }
    }
    if(plan.live) for(int cell=0;cell<mw*mh;++cell) if(inFrame(cell) && plan.seen[cell] && !plan.visible[cell] && (!book.enabled || !book.maps[plan.kind].chart[cell]))
        rect({ox+(cell%mw-left)*side,oy+(cell/mw-top)*side,side,side},ink(0x171e29,.60f));
    if(book.enabled) for(int cell=0;cell<mw*mh;++cell) if(inFrame(cell) && book.maps[plan.kind].pins[cell])
        point(ox+(cell%mw-left+.78f)*side,oy+(cell/mw-top+.21f)*side,std::max(2.f,side*.1f),ink(0xf08669));
    std::array<int,guardCount+1> positions{};positions[0]=e.cell;
    for(int i=0;i<guardCount;++i) positions[i+1]=e.guards[i].cell;
    if(boardTurn_!=e.turn || boardRoute_!=g.escapeRoute() || newPawns_!=positions) {
        oldPawns_=boardRoute_==g.escapeRoute() && boardTurn_==e.turn-1 ? newPawns_ : positions;
        newPawns_=positions;boardTurn_=e.turn;boardRoute_=g.escapeRoute();boardTime_=uiSeconds_;
    }
    const float blend=ui.reduced ? 1 : smooth((uiSeconds_-boardTime_)/.13f);
    auto pawn=[&](int i,Ink coat,bool guard) {
        const int a=oldPawns_[i],z=newPawns_[i];
        if(!inFrame(z)) return;
        float x=ox+(mix(inFrame(a) ? a%mw : z%mw,z%mw,blend)-left+.5f)*side,y=oy+(mix(inFrame(a) ? a/mw : z/mw,z/mw,blend)-top+.5f)*side;
        point(x,y+2,side*.36f,ink(0x20252b));
        point(x,y,side*.31f,coat);point(x-side*.10f,y-1,side*.039f,dark);point(x+side*.1f,y-1,side*.039f,dark);
        if(guard) round({x-side*.32f,y-side*.25f,side*.64f,side*.12f},2,ink(0x273d51));
    };
    if(plan.live) {
        for(int id=0;id<inmateCount;++id) {
            const auto& member=plan.members[id];if(member.cell<0 || member.state || !inFrame(member.cell) || !plan.visible[member.cell]) continue;
            point(ox+(member.cell%mw-left+.46f)*side,oy+(member.cell/mw-top+.55f)*side,side*.26f,ink(0x91d2b0));
        }
    } else if(g.escapeRoute()==1) for(int i=std::min(3,g.crewCount())-1;i>=0;--i) {
        int cell=e.trail[i];point(ox+(cell%mw+.5f)*side,oy+(cell/mw+.56f)*side,side*.22f,ink(0x92c7a6));
    }
    for(int i=0;i<guardCount;++i) if(e.guards[i].actor>=0 && !e.guards[i].waiting && (!plan.live || plan.visible[e.guards[i].cell])) pawn(i+1,e.guards[i].alert ? ink(0xe58368) : ink(0x9ab5c2),true);
    pawn(0,ink(0xf2c37d),false);
    float y=oy+19;
    auto lineOf=[&](std::string words,float size,Ink c){for(auto& line:wrap(words,size,width,1)){label(rail,y,line,size,c,1);y+=size+5;}y+=6;};
    if(book.survey) {
        int carried=0,ready=1,crew=1;for(int n:book.haul) carried+=n;
        for(int id=0;id<inmateCount;++id) if(plan.members[id].cell>=0) {++crew;if(!plan.members[id].state && plan.members[id].cell==mw+1) ++ready;}
        lineOf("Satchel "+std::to_string(carried)+"    Shields "+std::to_string(e.shields),15,gold);
        if(e.cell==mw+1 && crew>1) lineOf(std::to_string(ready)+" of "+std::to_string(crew)+" at the arch",13,pale);
    } else lineOf("Seals "+std::to_string(std::popcount(unsigned(e.seals)))+" / 3     Shields "+std::to_string(e.shields),15,gold);
    if(book.enabled) lineOf(std::string(std::array{"Lantern","Mosaic","Bell","Orchard"}[(e.cell%mw>=mw/2)+2*(e.cell/mw>=mh/2)])+" wing / "+(book.noticed ? "Alarm raised" : "No alarm"),14,book.noticed ? ink(0xef947c) : gold);
    lineOf(e.line,14,pale);
    if(plan.live) lineOf(plan.kind==1 ? "@   Stock bell     %   Shutter" : plan.kind==2 ? "$   Audit bell     %   Shutter" : "Green figures are your crew.",12,gold);
    if(book.enabled) lineOf("Diamond / find     Arch / return",12,muted);
    else lineOf("Cameras alert patrols. Wire and active pulse gates cost a shield or health.",13,muted);
    if(!book.survey) lineOf("X   Exit     Red cap   Alert officer",12,muted);
    lineOf(book.clock.enabled ? "Hold WASD or arrows. Click an arrow to keep walking. Space stops." : "Arrows or WASD to move. Space to wait.",13,pale);
    if(book.clock.enabled) lineOf(g.lawfulSurvey() ? "Visitor hours / signed in. Traps off. Taking stock breaks the pass." :
        g.visitorHours(plan.kind) ? "Restricted operation / gallery traps off." : "Restricted hours / patrols active.",12,gold);
    int pos=0;
    for(auto title:{"Up","Right","Down","Left","Wait"}) {
        const float col=(width-8)/3;
        button({rail+(pos%3)*(col+4),y+35*(pos/3),col,31},title,Command::Encounter,encounterCode(EncounterAction::Move,pos));
        ++pos;
    }
    if(book.enabled) {
        button({rail,y+73,width*.51f-3,28},"Mark chart",Command::FieldDo,fieldCode(FieldAction::Mark));
        button({rail+width*.51f+3,y+73,width*.49f-3,28},ui.mapWide ? "Close view" : "Full chart",Command::FieldZoom,0);
        y+=34;
        if(book.clock.enabled && book.survey) {
            char item=g.mazeTile(e.cell);
            if(item>='a' && item<='a'+cashFind && g.lawfulSurvey()) {button({rail,y+75,width,26},"Take marked stock (offence)",Command::FieldDo,fieldCode(FieldAction::Gather));y+=30;}
            bool near=std::ranges::any_of(e.guards,[&](const auto& guard){return guard.actor>=0 && !guard.waiting && std::abs(guard.cell%mw-e.cell%mw)+std::abs(guard.cell/mw-e.cell/mw)<=1;});
            if(near) {button({rail,y+75,width,26},"Confront patrol (reported)",Command::FieldDo,fieldCode(FieldAction::Challenge));y+=30;}
        }
        if(book.survey && e.cell==mw+1) {button({rail,y+77,width,29},"Return with satchel",Command::FieldDo,fieldCode(FieldAction::ComeHome));y+=33;}
    }
    if(plan.live && !book.survey && e.seals==7 && e.cell==plan.exit)
        button({rail,y+116,width,32},"Leave with those at exit",Command::PlanOrder,planCode(PlanAction::Extract));
    button({rail,y+79,width,32},g.lawfulSurvey() ? "Sign out of the gallery" : book.enabled ? "Surrender" : "Call off the attempt",Command::Encounter,encounterCode(EncounterAction::Withdraw));
}

void Interface::peoplePanel(const Game& g,const Screen& ui,Rect b) {
    const float x=b.x+23,w=b.w-46,y=b.y;
    const auto roster=g.scenePeople();
    if(roster.empty()) {label(x,y+90,"Nobody is nearby right now.",15,faded);return;}
    const float gap=5, col=(w-gap*3)/4;
    for(unsigned i=0;(ui.legacyControls || !g.operations()) && i<roster.size();++i) {
        const auto actor=roster[i];
        button({x+(i%4)*(col+gap),y+70+(i/4)*28.f,col,26},g.personName(actor),Command::SelectInmate,actor,ui.inmate==actor,true);
    }
    const int actor=ui.inmate;
    const float tabs=y+(ui.legacyControls || !g.operations() ? 130.f : 77.f), start=tabs+37;
    if(std::find(roster.begin(),roster.end(),actor)==roster.end()) {
        label(x,start+20,"Choose someone to see the conversation, trade and meeting options.",13,faded);
        return;
    }
    constexpr std::array sections{"Talk","Information","Trade","Private meeting"};
    for(int i=0;(ui.legacyControls || !g.operations()) && i<4;++i)
        button({x+i*(col+gap),tabs,col,28},sections[i],Command::PeopleTab,i,ui.peopleTab==i,true);
    const bool illustrated=g.operations() && !ui.legacyControls;
    if(illustrated) {
        if(ui.peopleTab!=4) button({x,tabs,104,27},"< Topics",Command::PeopleTab,4,false,true);
        label(x+(ui.peopleTab==4 ? 0 : 117),tabs+21,g.personName(actor),19,evergreen,2);
        if(ui.peopleTab==4 || ui.peopleTab==5 || ui.peopleTab==6 || ui.peopleTab==7) {
            const float stageHeight=std::min(216.f,b.h-220);
            Rect stage{x,start,w*.43f,stageHeight};
            illustratedCard(stage,ink(g.isWarden(actor) ? 0xb3c5c5 : 0xdab888),10);
            const float floor=stage.y+stage.h*.76f;
            round({stage.x+14,stage.y+13,stage.w*.45f,stage.h*.39f},5,ink(0x536a71));
            rect({stage.x+18,stage.y+17,stage.w*.45f-8,stage.h*.39f-8},ink(0xb3c8bd));
            for(int n=1;n<4;++n) rect({stage.x+14+n*stage.w*.11f,stage.y+16,3,stage.h*.39f-7},ink(0x626d69));
            rect({stage.x+3,floor,stage.w-6,stage.h*.23f-2},ink(0xad9477));
            rule(stage.x+4,floor,stage.w-8,ink(0x766758));
            const auto first=vertices_->size();
            portrait(stage.x+stage.w*.52f,stage.y+stageHeight*1.59f,stageHeight/115,actor,true,ui.reduced,&g);
            for(auto i=first;i<vertices_->size();++i) (*vertices_)[i].y=std::min((*vertices_)[i].y,(stage.y+stage.h-3)*scale_);
            const float cx=x+stage.w+14,cw=w-stage.w-14;
            int row=0;
            auto choice=[&](std::string words,Command command,int arg) {
                button({cx,start+row*33.f,cw,29},words,command,arg,false,true);++row;
            };
            if(ui.peopleTab==4) {
                if(g.socialLife().enabled) choice("Got a minute to chat?",Command::SocialChoice,Game::socialCode(actor,Game::SocialMove::Open));
                const auto greeting=g.invitation().actor==actor ? "About your invitation..." :
                    g.question().actor==actor ? "About your question..." :
                    g.publicPlace()==PublicPlace::Common && !g.isWarden(actor) ? "Talk or play ball" : "How are you holding up?";
                const auto plan=g.proposesEscape(actor) ? "Tell me about your plan." :
                    g.isWarden(actor) ? "Ask about operations" : "Have you thought about getting out?";
                for(auto [title,n]:{std::pair{greeting,0},{"Can I ask you something?",1},{"Let's make a deal.",2},
                    {g.inCorner() ? "About this meeting..." : "Can we talk somewhere private?",3},{plan,5}})
                    choice(title,Command::PeopleTab,n);
                choice("Start a confrontation",Command::Encounter,encounterCode(EncounterAction::Fight,actor));
            } else if(ui.peopleTab==7) {
                using Move=Game::SocialMove;using Stage=Game::ChatStage;const auto& life=g.socialLife();
                auto speak=[&](std::string words,Move move,int topic=0){choice(words,Command::SocialChoice,Game::socialCode(actor,move,topic));};
                if(life.stage==Stage::Choosing || life.stage==Stage::Answered) {
                    for(int n=0;n<int(Game::smallTopics.size());++n)
                        button({cx+(n%2)*(cw+4)/2,start+(n/2)*32.f,(cw-4)/2,28},Game::smallTopics[n],Command::SocialChoice,Game::socialCode(actor,Move::Topic,n),false,true);
                    row=4;
                } else if(life.stage==Stage::Talking) {
                    constexpr std::array listen{"That sounds like a good memory.","I like hearing what people listen to.","I get why that stuck with you.","That sounds like a long shift.","I've noticed that light too.","Thanks for telling me about them.","I like that way of reading it.","I can picture that street."};
                    constexpr std::array ask{"What else do you remember?","What would you put on next?","What made a game worth playing?","What did you learn from it?","What do you notice first?","What little things do you miss?","What makes a good read for you?","What was it like living there?"};
                    constexpr std::array rude{"Spare me the menu review.","Your taste sounds dreadful.","That's why nobody picked you.","Sounds like you just complain.","Fascinating. A person saw a cloud.","No wonder they want a break.","Did you actually finish a book?","Glad I never lived there."};
                    speak(listen[life.topic],Move::Listen);speak(ask[life.topic],Move::Ask);speak(rude[life.topic],Move::Dismiss);
                    if(g.prisonMap().enabled) {
                        speak("I see it differently.",Move::Disagree);
                        speak("Change the subject",Move::ChangeSubject);
                    }
                } else if(life.stage==Stage::Refused) speak("Come on. I'm still talking.",Move::Insist);
                speak(life.stage==Stage::Refused ? "I'll give you some space." : "I'll let you get back to it.",Move::Leave);
            } else if(ui.peopleTab==5) {
                choice("What have you prepared?",Command::Encounter,encounterCode(EncounterAction::AskPlan,actor));
                choice("Show what I'm bringing",Command::Encounter,encounterCode(EncounterAction::ShowKit,actor));
                choice(g.proposesEscape(actor) ? "Join their team" : "Ask them to join",Command::Encounter,encounterCode(EncounterAction::Invite,actor));
                if(g.plan().enabled && g.sealOfficer()==actor)
                    choice("Risk taking the blue office seal",Command::PlanOrder,planCode(PlanAction::Badge,actor));
            } else {
                bool found=false;
                for(int i=0;i<int(arenaGear.size());++i) if(g.gearAvailable(actor,i)>0) {
                    const int id=actor*64+i;
                    choice(std::string(arenaGear[i].name)+" / "+std::to_string(g.gearPrice(actor,i))+" cr",Command::Encounter,encounterCode(EncounterAction::BuyGear,id));
                    if(i<3 && g.personalStock(Goods::ShiftVoucher)) choice("Offer a shift voucher instead",Command::Encounter,encounterCode(EncounterAction::Barter,id));
                    found=true;
                }
                if(!found) label(cx,start+27,"Nothing spare to offer today.",14,faded);
            }
            float by=start+std::max(stageHeight,row*33.f)+12;
            illustratedCard({x,by,w,std::max(62.f,b.y+b.h-by-15)},ink(0xfff0cf),10);
            float ty=by+26;
            const auto words=g.contactLabel()==g.personName(actor) ? g.contactLine() : g.greeting(actor);
            for(auto& line:wrap(words,16,w-30,3)) {label(x+15,ty,line,16,dark,3);ty+=20;}
            return;
        }
    }
    const auto act=[&](Rect area,std::string_view text,CommunityAction action,int mode=0,bool strong=false) {
        button(area,text,Command::Contact,int(action)*8+mode,false,true,strong);
    };
    const auto price=[&](float at,int shownPrice,std::string_view verb="Offer") {
        const float right=x+w;
        label(x,at+17,std::string(verb)+" "+std::to_string(shownPrice)+" cr",13,dark,1);
        button({right-60,at,28,26},"-",Command::OfferPrice,-1,false,true);
        button({right-28,at,28,26},"+",Command::OfferPrice,1,false,true);
    };
    const auto changeGood=[&](float at,std::string_view cue) {
        label(x,at+18,std::string(cue)+goodsNames[ui.good],13,dark,1);
        button({x+w-60,at,28,26},"<",Command::ChooseGood,(ui.good+int(Goods::Count)-1)%int(Goods::Count),false,true);
        button({x+w-28,at,28,26},">",Command::ChooseGood,(ui.good+1)%int(Goods::Count),false,true);
    };
    const float half=(w-6)/2;
    if(ui.peopleTab==0) {
        act({x,start,half,32},"Talk with "+g.personName(actor),CommunityAction::Talk,0,true);
        if(g.publicPlace()==PublicPlace::Common && !g.isWarden(actor))
            act({x+half+6,start,half,32},"Play ball",CommunityAction::Sport);
        if(g.invitation().actor==actor) {
            label(x,start+54,std::string("Invitation / ")+meetingNames[g.invitation().reason],15,dark,1);
            act({x,start+64,half,28},"Accept invitation",CommunityAction::Accept);
            act({x+half+6,start+64,half,28},"Decline",CommunityAction::Decline);
        } else if(g.question().actor==actor) {
            label(x,start+52,std::string("Asked about ")+infoNames[g.question().topic]+(g.question().topic==2 ? " (hundreds of portions)" : ""),14,dark,1);
            button({x,start+61,half,30},"Estimate / "+ui.estimateText+(ui.editEstimate ? "|" : ""),Command::EditEstimate,0,ui.editEstimate,true);
            act({x+half+6,start+61,half,30},"Pass on the question",CommunityAction::DeclineQuestion);
            price(start+96,ui.offerPrice,"Charge");
            changeGood(start+128,"Request item / ");
            act({x,start+161,half,30},"Answer for "+std::to_string(ui.offerPrice)+" cr",CommunityAction::Answer,0,true);
            act({x+half+6,start+161,half,30},"Answer in exchange for item",CommunityAction::Answer,1);
        }
        if(g.incidentOpen() && (!illustrated || g.isWarden(actor)))
            button({x,start+199,w,32},"File an incident report",Command::FileIncident,0,false,true);
    } else if(ui.peopleTab==1) {
        const float third=(w-10)/3;
        for(int i=0;i<int(infoNames.size());++i)
            button({x+(i%3)*(third+5),start+(i/3)*30.f,third,27},infoNames[i],Command::ChooseTopic,i,ui.topic==i,true);
        price(start+67,ui.offerPrice);
        act({x,start+97,half,31},"Ask for free",CommunityAction::AskInfo,1);
        act({x+half+6,start+97,half,31},"Ask with "+std::to_string(ui.offerPrice)+" cr",CommunityAction::AskInfo,0,true);
        changeGood(start+135,"Offer item / ");
        act({x,start+167,g.operations() ? half : w,28},"Ask in exchange for item",CommunityAction::AskInfoForItem);
        if(g.operations()) button({x+half+6,start+167,half,28},"Request a clinic note",Command::HomeAction,
            65536*int(HomeAction::AskNote)+actor*16+ui.offerPrice,false,true);
        if(g.operations())
            button({x,start+200,w,27},ui.paperJob>=0 ? "Ask about the selected work pool" : "Select an assignment on the wall timetable",
                ui.paperJob>=0 ? Command::AskWork : Command::Daily,0,false,true);
        if(g.field().clock.enabled && !g.prisonMap().enabled) {
            const int k=std::clamp(ui.mapDistrict,0,2);
            button({x,start+233,third,26},std::string("Map / ")+planTargets[k],Command::MapDistrict,(k+1)%3,false,true);
            button({x+third+5,start+233,third,26},"Ask for a sketch",Command::FieldDo,fieldCode(FieldAction::Sketch,actor,k),false,true);
            button({x+2*(third+5),start+233,third,26},"Offer 3 cr for notes",Command::FieldDo,fieldCode(FieldAction::Sketch,actor,k+3),false,true);
        }
        if(g.prisonMap().enabled) {
            button({x,start+230,half,27},"Ask about corridors",Command::PrisonMap,mapCode(MapMove::AskRoute,actor*32),false,true);
            if(ui.offerPrice>0) button({x+half+6,start+230,half,27},"Offer "+std::to_string(ui.offerPrice)+" cr for a sketch",
                Command::PrisonMap,mapCode(MapMove::AskRoute,actor*32+ui.offerPrice),false,true);
            const auto& notes=g.prisonMap().notes;
            std::vector<int> ready;
            for(int id=0;id<actorCount;++id) if(id!=actor && notes[id].topic>=0) ready.push_back(id);
            if(!ready.empty()) {
                const auto it=std::ranges::find(ready,ui.profileActor);
                const int n=it==ready.end() ? 0 : int(it-ready.begin());
                button({x,start+263,half,28},notes[ready[n]].name,Command::ProfileActor,ready[(n+1)%ready.size()],false,true);
                button({x+half+6,start+263,half,28},"Offer this note for 2 cr",Command::PrisonMap,mapCode(MapMove::SellNote,actor*64+ready[n]),false,true);
            }
        }
        if(illustrated && g.field().enabled) {
            const auto crew=g.teamRoster();
            if(g.isWarden(actor) || std::ranges::find(crew,actor)!=crew.end())
                button({x,start+(g.prisonMap().enabled ? 296 : 265),w,26},g.isWarden(actor) ? "Ask about the duty cards" : "Discuss crew business",
                    Command::FieldOpen,64+actor,false,true);
        }
    } else if(ui.peopleTab==2 && illustrated && g.trading()) {
        const float top=start+2,third=(w-10)/3;
        const bool pending=ui.dealCounter.has_value();
        const auto& terms=pending ? *ui.dealCounter : ui.dealDraft;
        auto slip=[&](float left,int side) {
            const bool mine=side==0;
            const auto& amounts=mine ? terms.give : terms.want;
            const int cash=mine ? terms.pay : terms.charge;
            const float right=left+half;
            auto items=g.exchangeOptions(actor,mine);
            if(items.size()>1) items.erase(items.begin());
            illustratedCard({left,top,half,220},ink(mine ? 0xe8cfab : 0xc3d6c5));
            label(left+12,top+20,mine ? "FROM ELI" : "FROM "+g.personName(actor),13,evergreen,1);
            if(!pending && ui.dealCatalog==side) {
                constexpr int rows=6;
                const int pages=(int(items.size())+rows-1)/rows;
                const int page=std::clamp(ui.dealCatalogPage,0,pages-1);
                button({right-67,top+6,58,21},"Cancel",Command::DealCatalog,-1,false,true);
                for(int j=0;j<rows && j+page*rows<int(items.size());++j) {
                    const int id=items[j+page*rows];
                    if(id==Game::exchangeEmpty) break;
                    const float y=top+34+j*25.f;
                    const Rect row{left+10,y,half-20,22};
                    const bool hover=bind(row,mine ? Command::DealOffer : Command::DealWant,id);
                    round(row,3,hover ? ink(0xe2b680) : ink(0xfcf0d7));
                    auto title=g.exchangeLabel(id);
                    while(title.size()>1 && measure(title,12,1)>half-116) title.pop_back();
                    if(title!=g.exchangeLabel(id)) title+="...";
                    label(left+17,y+15,title,12,dark,1);
                    const auto count=std::to_string(g.exchangeStock(actor,id,mine))+" held";
                    label(right-17-measure(count,11,1),y+15,count,11,evergreen,1);
                }
                if(page>0) button({left+10,top+188,61,22},"Earlier",Command::DealCatalog,2*(page-1)+side,false,true);
                if(page+1<pages) button({right-71,top+188,61,22},"More",Command::DealCatalog,2*(page+1)+side,false,true);
                return Game::exchangeEmpty;
            }
            std::vector<int> lines;
            const auto& initial=mine ? ui.dealDraft.give : ui.dealDraft.want;
            for(int id=0;id<Game::exchangeEmpty;++id) if(amounts[id] || (pending && initial[id])) lines.push_back(id);
            int pages=std::max(1,(int(lines.size())+2)/3),page=std::clamp(ui.dealPages[side],0,pages-1);
            if(pages>1) {
                button({right-82,top+5,31,19},"<",Command::DealPage,2*((page+pages-1)%pages)+side,false,true);
                button({right-46,top+5,31,19},">",Command::DealPage,2*((page+1)%pages)+side,false,true);
            }
            if(lines.empty()) label(left+12,top+44,"No items on this slip",13,faded);
            for(int j=0;j<3 && page*3+j<int(lines.size());++j) {
                int id=lines[page*3+j];
                auto condition=g.exchangeCondition(actor,id,mine,0,amounts[id]);
                if(ui.incomingBid && amounts[id]>g.exchangeStock(actor,id,mine)) condition="Unavailable";
                auto title=std::to_string(amounts[id])+" x "+g.exchangeLabel(id);
                if(pending && initial[id]!=amounts[id]) title+=" (was "+std::to_string(initial[id])+")";
                label(left+12,top+45+j*18,title,13,pending && initial[id]!=amounts[id] ? reddish : dark,1);
                if(!condition.empty()) label(right-88,top+45+j*18,condition,11,faded);
            }
            rule(left+10,top+90,half-20,ink(0xa49176));
            auto it=std::find(items.begin(),items.end(),mine ? ui.dealOffer : ui.dealWant);
            int index=it==items.end() ? 0 : int(it-items.begin()),id=items[index],count=int(items.size());
            if(!pending && id!=Game::exchangeEmpty) {
                auto cmd=mine ? Command::DealOffer : Command::DealWant;
                button({left+9,top+99,28,23},"<",cmd,items[(index+count-1)%count],false,true);
                button({right-37,top+99,28,23},">",cmd,items[(index+1)%count],false,true);
                const auto name=g.exchangeLabel(id);
                button({left+43,top+99,half-86,23},name,Command::DealCatalog,side,false,true);
                const auto condition=g.exchangeCondition(actor,id,mine,std::min(amounts[id],g.exchangeStock(actor,id,mine)-1));
                label(left+12,top+143,std::to_string(g.exchangeStock(actor,id,mine))+" held"+(condition.empty() ? "" : " / "+condition),12,faded);
                if(amounts[id]>0) button({right-117,top+126,55,24},"Remove",Command::DealQuantity,id*4+side*2,false,true);
                if(amounts[id]<g.exchangeStock(actor,id,mine)) button({right-58,top+126,48,24},"Add",Command::DealQuantity,id*4+side*2+1,false,true);
            } else if(pending) label(left+12,top+126,"Proposed by "+g.personName(actor),13,evergreen,1);
            auto cashLine=std::to_string(cash)+" credits";
            const int oldCash=mine ? ui.dealDraft.pay : ui.dealDraft.charge;
            if(pending && oldCash!=cash) cashLine+=" (was "+std::to_string(oldCash)+")";
            label(left+12,top+191,cashLine,16,pending && oldCash!=cash ? reddish : dark,1);
            if(!pending) for(int n=0;n<3;++n)
                button({right-120+n*37.f,top+173,33,25},std::array{"-1","+1","+5"}[n],Command::DealCash,side*4+n,false,true);
            return id;
        };
        slip(x,0);int wanted=slip(x+half+6,1);
        if(ui.dealCatalog>=0 && !pending) return;
        if(ui.incomingBid) {
            const bool first=pending && terms.encode()==g.socialLife().bid.encode();
            button({x,top+228,third,30},pending ? (first ? "Accept offer" : "Accept counteroffer") : "Send my counteroffer",Command::DealSubmit,0,false,true,true);
            if(pending) button({x+third+5,top+228,third,30},"Make a counteroffer",Command::BidReply,1,false,true);
            button({x+2*(third+5),top+228,third,30},"Decline trade",Command::BidReply,0,false,true);
        } else if(pending) {
            button({x,top+228,half,30},"Accept counteroffer",Command::DealSubmit,0,false,true,true);
            button({x+half+6,top+228,half,30},"Decline and revise",Command::DealDecline,0,false,true);
        } else {
            button({x,top+228,w,30},"Propose trade",Command::DealSubmit,0,false,true,true);
            button({x,top+266,third,25},"Offer a gift",Command::FieldOpen,128+actor,false,true);
            button({x+third+5,top+266,third,25},"Ask about gear",Command::PeopleTab,6,false,true);
            if(!g.isWarden(actor) && wanted<int(Goods::Count))
                button({x+2*(third+5),top+266,third,25},"Risk taking item",Command::Contact,int(CommunityAction::TakeFrom)*8+3,false,true);
        }
    } else if(ui.peopleTab==2 && illustrated) {
        const float cardH=102.f, cy=start+5;
        illustratedCard({x,cy,half,cardH},ink(0xe8cfab));
        illustratedCard({x+half+6,cy,half,cardH},ink(0xc3d6c5));
        auto picker=[&](float left,bool mine) {
            int good=mine ? ui.good : ui.wanted;
            label(left+13,cy+23,mine ? "FROM YOUR LOCKER" : "ASK THEM FOR",11,faded,1);
            label(left+13,cy+49,goodsNames[good],19,dark,2);
            const auto command=mine ? Command::ChooseGood : Command::SetWanted;
            button({left+12,cy+62,40,26},"<",command,(good+15)%16,false,true);
            button({left+half-52,cy+62,40,26},">",command,(good+1)%16,false,true);
            if(mine) label(left+65,cy+80,std::to_string(g.personalStock(Goods(good)))+" held",12,dark);
        };
        picker(x,true);picker(x+half+6,false);
        button({x,cy+113,half,32},"Propose this swap",Command::Encounter,encounterCode(EncounterAction::Swap,actor*256+ui.good*16+ui.wanted),false,true,true);
        act({x+half+6,cy+113,half,32},"Offer your item as a gift",CommunityAction::Offer,1);
        price(cy+157,ui.offerPrice,"Credit offer");
        act({x,cy+190,half,30},"Sell "+std::string(goodsNames[ui.good]),CommunityAction::Offer);
        // Buying uses the request on the right-hand slip.
        button({x+half+6,cy+190,half,30},"Buy "+std::string(goodsNames[ui.wanted]),Command::Contact,int(CommunityAction::Buy)*8+2,false,true);
        button({x,cy+227,half,29},"Ask about equipment",Command::PeopleTab,6,false,true);
        if(!g.isWarden(actor)) act({x+half+6,cy+227,half,29},"Risk taking "+std::string(goodsNames[ui.wanted]),CommunityAction::TakeFrom,2);
    } else if(ui.peopleTab==2) {
        const float goodsTop=start;
        constexpr int pages=int(Goods::Count)/4;
        const int page=std::clamp(ui.goodsPage,0,pages-1);
        for(int i=0;i<4;++i) {
            const int good=page*4+i;
            const auto item=Goods(good);
            std::string text=goodsNames[good];
            if(g.personalStock(item)>0) text+=" ("+std::to_string(g.personalStock(item))+")";
            button({x+i*(col+gap),goodsTop,col,30},text,Command::ChooseGood,good,ui.good==good,true);
        }
        if(page>0) button({x,goodsTop+34,59,25},"Prev",Command::GoodsPage,-1,false,true);
        label(x+w/2-19,goodsTop+51,std::to_string(page+1)+" / "+std::to_string(pages),12,faded);
        if(page+1<pages) button({x+w-59,goodsTop+34,59,25},"Next",Command::GoodsPage,1,false,true);
        price(goodsTop+64,ui.offerPrice);
        act({x,goodsTop+102,half,32},"Ask to buy "+std::string(goodsNames[ui.good]),CommunityAction::Buy);
        act({x+half+6,goodsTop+102,half,32},"Offer to sell "+std::string(goodsNames[ui.good]),CommunityAction::Offer,0,true);
        act({x,goodsTop+141,half,29},"Give as a gift",CommunityAction::Offer,1);
        if(!g.isWarden(actor)) act({x+half+6,goodsTop+141,half,29},"Risk taking the item",CommunityAction::TakeFrom);
    } else {
        if(g.inCorner()) act({x,start,w,32},"Return to the group",CommunityAction::Leave,0,true);
        else for(int i=0;i<int(meetingNames.size());++i)
            act({x,start+i*36.f,w,31},std::string("Invite / ")+meetingNames[i],CommunityAction::Invite,i);
        if(!illustrated) {
            label(x,start+129,"A confrontation can lead to injury and disciplinary action.",13,reddish,1);
            act({x,start+141,w,31},"Start a confrontation",CommunityAction::Confront);
        }
    }
    if(illustrated) illustratedCard({x,b.y+b.h-83,w,70},ink(0xffefce));
    float reply=b.y+b.h-(illustrated ? 61 : 50);
    for(const auto& line:wrap(!ui.notice.empty() ? ui.notice : illustrated && ui.peopleTab==2 && !ui.dealReply.empty() ? g.personName(actor)+": "+ui.dealReply : illustrated && g.contactLabel()!=g.personName(actor) ? g.greeting(actor) : g.contactLabel()+": "+g.contactLine(),13,w-20)) {
        if(reply>b.y+b.h-8) break;
        label(x+8,reply,line,13,dark);reply+=16;
    }
}
void Interface::salePanel(const Game& g,const Screen& ui,Rect b) {
    const float x=b.x+23,w=b.w-46,y=b.y;
    button({x,y+73,110,28},"Property",Command::SellTab,0,ui.saleKind==0,true);
    button({x+117,y+73,110,28},"Cell fittings",Command::SellTab,1,ui.saleKind==1,true);
    label(x,y+121,"Send a price to the duty desk. A resident can buy it if they want it.",13,faded);
    const bool fitting=ui.saleKind==1;
    std::vector<int> saleable;
    for(int i=0;i<(fitting ? int(cellUpgrades.size()) : int(properties.size()));++i)
        if(fitting ? g.installed(CellUpgrade(i)) : g.stock(i)>0) saleable.push_back(i);
    const int pages=std::max(1,(int(saleable.size())+4)/5), page=std::clamp(ui.goodsPage,0,pages-1);
    for(int j=0;j<5 && page*5+j<int(saleable.size());++j) {
        const int id=saleable[page*5+j];
        button({x,y+134+j*31.f,w,28},fitting ? cellUpgrades[id].name : properties[id].name,
            Command::SaleItem,id,ui.saleItem==id,true);
    }
    if(saleable.empty()) label(x,y+154,"There is nothing of this type to sell.",14,faded);
    if(page>0) button({x,y+294,62,26},"Prev",Command::GoodsPage,-1,false,true);
    if(page+1<pages) button({x+w-62,y+294,62,26},"Next",Command::GoodsPage,1,false,true);
    if(ui.saleItem>=0) {
        label(x,y+344,"Asking price / "+std::to_string(ui.offerPrice)+" cr",14,dark,1);
        button({x+w-61,y+324,28,27},"-",Command::OfferPrice,-1,false,true);
        button({x+w-28,y+324,28,27},"+",Command::OfferPrice,1,false,true);
        button({x,y+362,w,33},"Send sale offer",Command::Contact,
            8*int(fitting ? CommunityAction::SellFitting : CommunityAction::SellCell),false,true,true);
    }
    if(!g.contactLine().empty()) {
        const auto reply=wrap(g.contactLine(),13,w);
        if(!reply.empty()) label(x,b.y+b.h-19,reply.front(),13,dark);
    }
}
void Interface::timetablePaper(const Game& g,const Screen& ui,Rect b) {
    const float x=b.x+22,w=b.w-44,y=b.y;
    const auto day=std::max<Tick>(0,ui.reviewDay);
    const auto plan=g.dailyPlan(day);
    const bool tomorrow=day==g.calendarDay()+1;
    button({x,y+72,72,25},"Today",Command::DayReview,0,!tomorrow,true);
    if(g.applicationsPosted() || g.planPosted()>g.calendarDay()) button({x+79,y+72,90,25},"Tomorrow",Command::DayReview,1,tomorrow,true);
    if(tomorrow && g.registrationRounds() && g.applicationsPosted())
        button({x+w-222,y+72,124,25},"Work application",Command::WorkForm,0,false,true);
    button({x+w-91,y+72,91,25},ui.onlyWork ? "All entries" : "Work only",Command::RotaFilter,0,ui.onlyWork,true);
    const auto stamp=[](int minutes) {
        return std::to_string(minutes/60)+":"+(minutes%60<10 ? "0" : "")+std::to_string(minutes%60);
    };
    std::string heading="DAY "+std::to_string(day+1)+"   /   MOVEMENT ROTA";
    if(ui.noticePause) heading+="   /   TIME PAUSED";
    label(x,y+120,heading,12,evergreen,1);
    std::string sub;
    if(tomorrow) {
        const auto close=480+g.registrationCloses()/g.minuteSteps();
        sub=g.tick()<g.registrationCloses() ? "Morning registration closes at "+stamp(int(close%1440))+
            ". Decisions are filed by midnight." : g.applicationsDecided() ? "The duty desk has posted its decisions." : "The desk is reviewing the applications. Check this paper later.";
    } else sub=g.sharedServicesSuspended() ? "Shared movements suspended on this wing." :
        "Follow each call at the time printed on this sheet.";
    label(x,y+141,sub,13,faded,1);
    if(tomorrow && (g.dailyFormLimits() || g.refinedServices()) && g.applicationsPosted() && g.tick()<g.registrationCloses()) {
        const auto filed=std::to_string(g.filedForms())+" / "+std::to_string(g.formAllowance())+" forms filed";
        label(x+w-measure(filed,12,1),y+122,filed,12,evergreen,1);
    }
    struct Entry {int start,end,job;std::string title,kind;};
    std::vector<Entry> entries;
    const auto add=[&](TimeWindow hours,std::string name,std::string kind) {
        if(hours && !ui.onlyWork) entries.push_back({hours.open,hours.close,-1,std::move(name),std::move(kind)});
    };
    constexpr std::array mealNames{"Breakfast","Lunch","Dinner"};
    const auto place=[&](PublicPlace site,std::string fallback,int sitting=0) {
        if(g.prisonMap().enabled) if(const int id=g.mapAssignmentRoom(site,day,eliSlot,sitting);id>=0)
            return g.prisonMap().rooms[id].name;
        return fallback;
    };
    for(unsigned i=0;i<plan.meals.size();++i) add(plan.meals[i],mealNames[i],place(PublicPlace::Dining,"Dining hall",i));
    add(plan.shop,"Shop opens",place(PublicPlace::Shop,"Shop"));
    add(plan.common,"Recreation period",place(PublicPlace::Common,"Common area"));
    if(g.prisonMap().enabled) add(plan.common,"Gym access",place(PublicPlace::Gym,"Gym"));
    add(plan.shower,"Shared showers",place(PublicPlace::Showers,"Shower block"));
    if(!ui.legacyControls) add(g.infirmaryHours(day),"Clinic consultations",place(PublicPlace::Infirmary,"Infirmary"));
    for(int i=0;i<g.workListingCount();++i) if(plan.work[i].start>=0)
        entries.push_back({plan.work[i].start,plan.work[i].end,i,
            g.refinedServices() && g.jobAt(i)==Action::Canteen ? "Stock the canteen" :
            std::string(g.assignmentTitle(i,plan)),"Work"});
    std::stable_sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return a.start<b.start;});
    rule(x,y+151,w,outline);
    label(x+4,y+167,"TIME",10,faded,1);
    label(x+113,y+167,"ACTIVITY",10,faded,1);
    label(x+w-97,y+167,"LOCATION / STATUS",10,faded,1);
    const int rows=std::max(4,int((b.h-300.f)/27.f));
    const int pages=std::max(1,(int(entries.size())+rows-1)/rows);
    const int page=std::clamp(ui.bookingPage,0,pages-1);
    if(entries.empty()) label(x,y+201,"No entries are scheduled for this view.",14,faded);
    for(int j=0;j<rows && page*rows+j<int(entries.size());++j) {
        const auto& entry=entries[page*rows+j];
        const float yy=y+176+j*27.f;
        const Rect row{x,yy,w,24};
        const bool hot=entry.job>=0 && bind(row,Command::RotaSelect,entry.job);
        const bool selected=entry.job>=0 && entry.job==ui.paperJob;
        rect(row,hot || selected ? soft : j%2==0 ? white : paper);
        const auto timing=stamp(entry.start)+" - "+stamp(entry.end);
        label(x+4,yy+16,timing,11,dark,1);
        label(x+113,yy+16,entry.title,12,selected ? evergreen : dark,1);
        std::string state=entry.kind;
        if(entry.job>=0 && g.booked(entry.job,tomorrow)) state=tomorrow ? "Approved" : "On your rota";
        else if(entry.job>=0 && tomorrow && g.workCrew(entry.job,true).eliApplied)
            state=g.applicationsDecided() ? "Declined" : "Submitted";
        label(x+w-4-measure(state,11,1),yy+16,state,11,state=="Approved" ? evergreen : faded,1);
    }
    const float foot=b.y+b.h-109;
    if(page>0) button({x,foot-26,58,22},"Prev",Command::DailyPage,-1,false,true);
    if(page+1<pages) button({x+w-59,foot-26,59,22},"Next",Command::DailyPage,1,false,true);
    label(x+w*.5f-17,foot-11,std::to_string(page+1)+" / "+std::to_string(pages),11,faded);
    rule(x,foot,w,outline);
    if(ui.paperJob>=0 && ui.paperJob<g.workListingCount()) {
        const auto job=g.jobAt(ui.paperJob);
        label(x,foot+19,info(job).label,13,evergreen,1);
        if(tomorrow) {
            const std::string_view signer="Applicant / Eli Mercer";
            label(x+w-measure(signer,11,1),foot+19,signer,11,faded,1);
        }
        const auto reason=g.assignmentReason(ui.paperJob,plan);
        if(!reason.empty()) label(x,foot+37,reason,11,dark);
        if(tomorrow && !g.registrationRounds() && g.tick()<g.registrationCloses() && !g.workCrew(ui.paperJob,true).eliApplied) {
            const auto state=g.workApplicationBarrier(ui.paperJob,ApplyMode(ui.applicationMode));
            label(x,foot+54,state.empty() ? g.trainingHint(ui.paperJob) : std::string_view(state),11,faded);
            constexpr std::array ways{"Regular","Ask a favour","Offer payment"};
            const float option=(w-12)*.18f;
            for(int i=0;i<3;++i)
                button({x+i*(option+5),foot+65,option,30},ways[i],Command::ApplicationMode,i,ui.applicationMode==i,true);
            const float start=x+3*(option+5);
            button({start,foot+65,x+w-start,30},"Submit application",Command::WorkApply,ui.paperJob*4+ui.applicationMode,false,true,true);
        } else if(tomorrow && g.workCrew(ui.paperJob,true).eliApplied) {
            const auto& crew=g.workCrew(ui.paperJob,true);
            label(x,foot+57,g.applicationsDecided() ? (crew.eli ? "The duty desk approved your application." : "The duty desk declined your application.") :
                "Received. The desk is reviewing the complete pool.",13,evergreen,1);
        }
    } else {
        const auto notice=g.dailyNotice(day);
        const auto begin=notice.find('\n')+1;
        float yy=foot+19;
        for(const auto& line:wrap(notice.substr(begin,notice.find('\n',begin)-begin),12,w)) {
            if(yy>foot+76) break;
            label(x,yy,line,12,faded);yy+=16;
        }
    }
}
void Interface::inventoryIcon(Rect box,int group,int item) {
    constexpr std::array palette{0x827653u,0x516d79u,0x75644fu,0x6e697du,0x557362u,0x92734du};
    round(box,6,ink(palette[(item+group*3)%palette.size()]));
    const auto c=pale;
    const float x=box.x,y=box.y,s=box.w;
    if(group==0) {
        if(item==0) {rect({x+s*.2f,y+s*.23f,s*.60f,s*.54f},c);point(x+s*.5f,y+s*.45f,s*.11f,coal);}
        else if(item==1 || item==2 || item==3) {rect({x+s*.25f,y+s*.20f,s*.51f,s*.62f},c);rule(x+s*.31f,y+s*.37f,s*.35f,coal);rule(x+s*.31f,y+s*.52f,s*.31f,coal);}
        else if(item==4 || item==6) {rect({x+s*.19f,y+s*.39f,s*.62f,s*.22f},c);for(int i=0;i<5;++i) rect({x+s*(.26f+i*.12f),y+s*.55f,s*.03f,s*.20f},c);}
        else if(item==5) {point(x+s*.43f,y+s*.53f,s*.20f,c);rect({x+s*.42f,y+s*.33f,s*.28f,s*.05f},c);}
        else if(item==7) {polygon({{x+.2f*s,y+.32f*s},{x+.36f*s,y+.19f*s},{x+.66f*s,y+.19f*s},{x+.82f*s,y+.32f*s},{x+.68f*s,y+.44f*s},{x+.68f*s,y+.78f*s},{x+.32f*s,y+.78f*s},{x+.32f*s,y+.44f*s}},c);}
        else if(item==8 || item==9) {rect({x+s*.27f,y+s*.34f,s*.46f,s*.42f},c);rect({x+s*.35f,y+s*.22f,s*.29f,s*.12f},c);}
        else {point(x+s*.5f,y+s*.56f,s*.23f,c);rect({x+s*.48f,y+s*.24f,s*.05f,s*.13f},c);}
    } else if(group==1) {
        point(x+s*.50f,y+s*.54f,s*.29f,c);
        const auto f=foods[item].kind;
        if(f==FoodKind::Soup) rect({x+s*.22f,y+s*.42f,s*.56f,s*.08f},coal);
        else if(f==FoodKind::Meal) {
            point(x+s*.45f,y+s*.48f,s*.09f,evergreen);point(x+s*.59f,y+s*.61f,s*.10f,coal);
        } else {point(x+s*.47f,y+s*.53f,s*.15f,ink(palette[(item+3)%palette.size()]));}
    } else if(group==2) {
        if(item==garmentCount) {
            round({x+s*.29f,y+s*.22f,s*.24f,s*.46f},s*.045f,c);
            round({x+s*.29f,y+s*.51f,s*.49f,s*.22f},s*.09f,c);
            rule(x+s*.30f,y+s*.34f,s*.22f,coal);
        } else if(garments[item].kind==GarmentKind::Top) polygon({{x+.17f*s,y+.34f*s},{x+.35f*s,y+.22f*s},{x+.65f*s,y+.22f*s},{x+.82f*s,y+.34f*s},{x+.67f*s,y+.48f*s},{x+.67f*s,y+.78f*s},{x+.33f*s,y+.78f*s},{x+.33f*s,y+.48f*s}},c);
        else if(garments[item].kind==GarmentKind::Trousers) {
            rect({x+s*.28f,y+s*.22f,s*.44f,s*.20f},c);
            rect({x+s*.28f,y+s*.40f,s*.17f,s*.40f},c);rect({x+s*.55f,y+s*.40f,s*.17f,s*.40f},c);
        } else {
            rect({x+s*.21f,y+s*.55f,s*.60f,s*.18f},c);rect({x+s*.23f,y+s*.35f,s*.23f,s*.24f},c);
        }
    } else if(group==5) {
        if(item==5) for(int i=0;i<3;++i) round({x+s*(.2f+i*.21f),y+s*.32f,s*.14f,s*.4f},2,gold);
        else if(item==0) {
            polygon({{x+.17f*s,y+.72f*s},{x+.26f*s,y+.80f*s},{x+.83f*s,y+.32f*s},{x+.67f*s,y+.18f*s}},c);
        } else if(item<3) {
            polygon({{x+.20f*s,y+.68f*s},{x+.78f*s,y+.20f*s},{x+.56f*s,y+.64f*s},{x+.27f*s,y+.77f*s}},c);
        } else {round({x+s*.17f,y+s*.32f,s*.66f,s*.16f},2,c);round({x+s*.22f,y+s*.43f,s*.17f,s*.26f},2,gold);}
    } else if(group==4) {
        if(item==0) round({x+s*.19f,y+s*.38f,s*.62f,s*.33f},s*.10f,c);
        else {
            round({x+s*.29f,y+s*.33f,s*.42f,s*.47f},s*.09f,c);
            rect({x+s*.40f,y+s*.23f,s*.20f,s*.12f},c);
            if(item==2) rule(x+s*.39f,y+s*.47f,s*.22f,coal);
        }
    } else if(group==6) {
        if(item==0 || item==6) round({x+s*.18f,y+s*.34f,s*.64f,s*.37f},s*(item==0 ? .12f : .035f),c);
        else if(item==1) {
            polygon({{x+.69f*s,y+.20f*s},{x+.82f*s,y+.35f*s},{x+.38f*s,y+.72f*s},{x+.25f*s,y+.55f*s}},c);
            round({x+s*.20f,y+s*.62f,s*.19f,s*.17f},s*.035f,gold);
        } else if(item==2) {
            rect({x+s*.29f,y+s*.20f,s*.46f,s*.62f},gold);
            rect({x+s*.22f,y+s*.28f,s*.46f,s*.56f},c);
            rule(x+s*.32f,y+s*.47f,s*.26f,coal);
        } else if(item==4) {
            round({x+s*.31f,y+s*.21f,s*.26f,s*.55f},s*.05f,c);
            round({x+s*.34f,y+s*.52f,s*.42f,s*.24f},s*.08f,c);
        } else if(item==5) {
            round({x+s*.23f,y+s*.29f,s*.52f,s*.49f},s*.06f,c);
            point(x+s*.59f,y+s*.40f,s*.077f,coal);
            rect({x+s*.33f,y+s*.19f,s*.20f,s*.13f},gold);
        } else {
            round({x+s*.22f,y+s*.39f,s*.56f,s*.30f},s*.09f,c);
            rule(x+s*.28f,y+s*.50f,s*.44f,coal);
            if(item==8) rect({x+s*.43f,y+s*.28f,s*.14f,s*.49f},gold);
        }
    } else if(group==7 || group==8) {
        const bool token=(group==7 && (item==5 || item==8 || item==9)) || (group==8 && (item==0 || item==8));
        if(token) {
            point(x+s*.50f,y+s*.52f,s*.28f,c);
            point(x+s*.50f,y+s*.52f,s*.15f,coal);
            point(x+s*.50f,y+s*.52f,s*.07f,gold);
        } else {
            round({x+s*.20f,y+s*.25f,s*.60f,s*.51f},s*.06f,c);
            rect({x+s*.28f,y+s*.35f,s*.15f,s*.14f},gold);
            rule(x+s*.48f,y+s*.40f,s*.23f,coal);
            rule(x+s*.28f,y+s*.61f,s*.39f,coal);
        }
    } else {
        rect({x+s*.27f,y+s*.18f,s*.46f,s*.66f},c);
        rule(x+s*.34f,y+s*.39f,s*.31f,coal);rule(x+s*.34f,y+s*.53f,s*.25f,coal);
    }
}
void Interface::lockerPanel(const Game& g,const Screen& ui,Rect b) {
    const float x=b.x+22,w=b.w-44,y=b.y;
    const bool shop=ui.lockerTab==4;
    constexpr std::array sections{"Belongings","Food & drink","Wardrobe","Clinic reports"};
    if(!shop) {
        const bool board=g.plan().enabled;const float tabWidth=board ? (w-20)/5 : (w-15)/4;
        if(board) button({x+4*(tabWidth+5),y+73,tabWidth,28},"Plan board",Command::PlanBoard,0,false,true);
        for(int i=0;i<4;++i) button({x+i*(tabWidth+5),y+73,tabWidth,28},sections[i],Command::LockerTab,i,ui.lockerTab==i,true);
    } else if(!g.storageEnabled()) label(x,y+90,"Clothing counter / Workwear, spares and better finishes",13,dark,1);
    if(g.storageEnabled()) {
        if(shop) deliveryChoice(ui,{x,y+75,w,25});
        else button({x+w-116,y+109,116,25},"Move items",Command::Inventory,int(StorageSite::Cell),false,true);
    }
    const int category=shop ? 2 : ui.lockerTab;
    std::vector<int> items;
    if(shop && ui.legacyControls) {
        button({x,b.y+b.h-40,125,26},"Body wash / 3 cr",Command::HomeAction,int(HomeAction::BuyWash)*65536,false,true);
        button({x+132,b.y+b.h-40,130,26},"Shampoo / 4 cr",Command::HomeAction,int(HomeAction::BuyWash)*65536+1,false,true);
    }
    constexpr std::array pantrySupplies{8,10,11};
    constexpr std::array bathItems{"Soap","Body wash","Shampoo"};
    constexpr int bathOffset=int(properties.size());
    constexpr int gearOffset=bathOffset+3;
    const auto gearItem=[&](int id){return category==0 && id>=gearOffset;};
    const auto bathItem=[&](int id) {return category==0 && id>=bathOffset && id<gearOffset;};
    const auto isPantry=[&](int i) {return std::ranges::find(pantrySupplies,i)!=pantrySupplies.end();};
    if(category==0) {
        for(int i=0;i<int(properties.size());++i) if(g.stock(i) && !isPantry(i)) items.push_back(i);
        for(int i=0;i<int(arenaGear.size());++i) if(g.encounters().gear[i]) items.push_back(gearOffset+i);
        for(int i=0;i<int(bathItems.size());++i) if(g.hygieneStock(i+1)) items.push_back(bathOffset+i);
    }
    if(category==1) {
        for(int i:pantrySupplies) if(g.stock(i)) items.push_back(foodCount+i);
        for(int i=0;i<foodCount;++i) if(g.packedFood(i)) items.push_back(i);
    }
    if(category==2) {
        if(!shop && g.catalogueShows(Action::Socks)) items.push_back(garmentCount);
        for(int i=0;i<garmentCount;++i)
            if(shop ? g.garment(i).state==GarmentState::Missing : g.garment(i).state!=GarmentState::Missing) items.push_back(i);
    }
    if(category==3) {
        items=g.lockerNotes();
        if(g.storageEnabled()) std::erase_if(items,[&](int id){return !g.storedCount(StorageSite::Cell,storageId(StorageKind::Note,id));});
    }
    const int pages=std::max(1,(int(items.size())+5)/6), page=std::clamp(ui.lockerPage,0,pages-1);
    if(items.empty()) label(x,y+137,"Nothing is stored here yet.",14,faded);
    const auto title=[&](int id) {
        if(gearItem(id)) return std::string(arenaGear[id-gearOffset].name);
        if(bathItem(id)) return std::string(bathItems[id-bathOffset]);
        if(category==0) return std::string(properties[id].name);
        if(category==1) return std::string(id>=foodCount ? properties[id-foodCount].name : foods[id].name);
        if(category==2) return std::string(id==garmentCount ? "Clean socks" : garments[id].name);
        return g.noteTitle(id);
    };
    const auto subtitle=[&](int id) {
        if(gearItem(id)) return std::to_string(g.encounters().gear[id-gearOffset])+" stored / Encounter kit";
        if(bathItem(id)) return std::to_string(g.hygieneStock(id-bathOffset+1))+" available / Optional at the shower";
        if(category==0) return std::string(properties[id].use);
        if(category==1 && id>=foodCount) return std::string(properties[id-foodCount].use);
        if(category==1) return std::string(foods[id].kind==FoodKind::Soup ? "A warm dish that also helps with thirst." :
            foods[id].kind==FoodKind::Snack ? "A small snack to take the edge off hunger." : foods[id].kind==FoodKind::Sweet ?
            "Something sweet for a change." : "A substantial meal to keep hunger down.");
        if(category==2) {
            if(id==garmentCount) {
                const int pairs=g.supplyStock(int(Supply::Socks));
                return pairs==0 ? std::string("No clean pairs left") : std::to_string(pairs)+(pairs==1 ? " pair available" : " pairs available");
            }
            return shop ? (g.stockedGarment(id) ? "Price / "+std::to_string(garments[id].price)+" cr" : std::string("Sold out")) :
                g.garmentCondition(id);
        }
        return std::string("Stored on paper");
    };
    for(int j=0;j<6 && page*6+j<int(items.size());++j) {
        const int id=items[page*6+j];
        const float col=(w-8)/2, top=y+(g.storageEnabled() && !shop ? 142 : 114)+(j/2)*49;
        const Rect tile{x+(j%2)*(col+8),top,col,45};
        const bool highlighted=bind(tile,Command::LockerSelect,id) || id==ui.lockerItem;
        illustratedCard(tile,highlighted ? soft : white,7);
        if(gearItem(id)) inventoryIcon({tile.x+6,tile.y+6,32,32},5,id-gearOffset);
        else if(bathItem(id)) inventoryIcon({tile.x+6,tile.y+6,32,32},4,id-bathOffset);
        else if(category==1 && id>=foodCount) inventoryIcon({tile.x+6,tile.y+6,32,32},0,id-foodCount);
        else inventoryIcon({tile.x+6,tile.y+6,32,32},category,id);
        label(tile.x+47,top+17,title(id),13,dark,1);
        label(tile.x+47,top+34,subtitle(id),10,faded);
    }
    const float moveSpace=g.storageEnabled() && !shop ? 28.f : 0.f;
    if(page>0) button({x,y+264+moveSpace,59,25},"Prev",Command::LockerPage,-1,false,true);
    if(page+1<pages) button({x+w-59,y+264+moveSpace,59,25},"Next",Command::LockerPage,1,false,true);
    if(pages>1) label(x+w*.5f-14,y+281+moveSpace,std::to_string(page+1)+" / "+std::to_string(pages),12,faded);
    if(shop && g.storageEnabled() && !ui.notice.empty()) label(x,y+b.h-23,ui.notice,12,evergreen,1);
    const int id=ui.lockerItem;
    if(std::find(items.begin(),items.end(),id)==items.end()) return;
    const float foot=y+307+moveSpace, half=(w-8)/2;
    label(x,foot,title(id),15,evergreen,1);
    const auto act=[&](Rect area,std::string_view words,HomeAction action,int item) {
        button(area,words,Command::HomeAction,int(action)*65536+item,false,true,true);
    };
    if(category==3) {
        std::vector<std::string> notes;
        std::istringstream copy(g.readLockerNote(id));
        for(std::string line;std::getline(copy,line);)
            for(auto& a:wrap(line,12,w-11)) notes.push_back(std::move(a));
        const int lines=std::max(2,int((b.h-371.f)/16)), from=std::min(ui.scroll,std::max(0,int(notes.size())-lines));
        for(int line=0;line<lines && from+line<int(notes.size());++line)
            label(x,foot+23+line*16,notes[from+line],12,dark);
        act({x+w-119,y+b.h-40,119,27},"Discard note",HomeAction::DiscardNote,id);
    } else if(category==2 && id==garmentCount) {
        if(const auto reason=g.unavailable(Action::Socks);!reason.empty()) label(x,foot+27,subtitle(id),13,faded);
        else button({x,foot+15,w,33},"Change socks",Command::Action,int(Action::Socks),false,true,true);
    } else if(category==2) {
        float yy=foot+19;
        for(const auto& line:wrap(garments[id].hint,12,w)) {label(x,yy,line,12,dark);yy+=15;}
        if(shop) act({x,yy+4,w,31},"Buy for "+std::to_string(garments[id].price)+" cr",HomeAction::BuyGarment,id);
        else if(g.garment(id).state==GarmentState::InLocker && g.wornGarment(int(garments[id].kind))!=id) {
            act({x,yy+4,half,31},"Put on",HomeAction::Wear,id);
            act({x+half+8,yy+4,half,31},"Put in laundry",HomeAction::Laundry,id);
        }
    } else if(category==1) {
        if(id<foodCount) button({x,foot+15,w,33},"Eat from the locker",Command::Food,3*64+id,false,true,true);
        else {
            const auto action=id-foodCount==8 ? Action::Tea : id-foodCount==10 ? Action::Fruit : Action::Oats;
            button({x,foot+15,w,33},info(action).label,Command::Action,int(action),false,true,true);
        }
    } else if(gearItem(id)) {
        label(x,foot+27,id==gearOffset+5 ? "Spent one round at a time during an encounter." :
            "Available in a confrontation. Firearms also require ammunition.",13,faded);
    } else if(bathItem(id)) {
        label(x,foot+27,"Select this product at a shower stall when you want to use it.",13,faded);
    } else {
        constexpr std::array uses{Action::Photo,Action::Draw,Action::Puzzle,Action::Study,Action::Music,Action::Mend,
            Action::Comb,Action::Clothes,Action::Tea,Action::SkinCare,Action::Fruit,Action::Oats};
        button({x,foot+15,w,33},info(uses[id]).label,Command::Action,int(uses[id]),false,true,true);
    }
}
void Interface::workForm(const Game& g,const Screen& ui,Rect b) {
    const float x=b.x+24,y=b.y,w=b.w-48;
    const auto day=g.calendarDay()+1;
    const auto plan=g.dailyPlan(day);
    const auto& round=g.registrationRound();
    const bool escorted=round.stage==RegistrationStage::Waiting;
    const bool open=g.registrationIsOpen();
    const auto time=[](int minutes) {
        return std::to_string(minutes/60)+":"+(minutes%60<10 ? "0" : "")+std::to_string(minutes%60);
    };
    const auto deadline=time(int((480+g.registrationCloses()/g.minuteSteps())%1440));
    rect({x,y+77,w,55},ink(0xe8e8da));
    rule(x,y+132,w,outline);
    label(x+10,y+96,"APPLICANT",10,faded,1);
    label(x+10,y+119,"Eli Mercer",18,dark,2);
    const float date=x+w*.34f;
    label(date,y+96,"ASSIGNMENT DATE",10,faded,1);
    label(date,y+119,"Day "+std::to_string(day+1),17,dark,2);
    const float officer=x+w*.64f;
    label(officer,y+96,escorted ? "COLLECTING OFFICER" : "REGISTRATION",10,faded,1);
    const std::string registration=escorted ? g.personName(round.officer) : open ? "Closes at "+deadline :
        g.applicationsDecided() ? "Decisions posted" : "Review in progress";
    label(officer,y+119,registration,13,dark,1);
    button({x,y+145,128,30},"Assignments",Command::FormTab,0,ui.formTab==0,true);
    button({x+134,y+145,158,30},"Skills and experience",Command::FormTab,1,ui.formTab==1,true);
    const std::string paused="CLOCK PAUSED";
    label(x+w-measure(paused,10,1),y+164,paused,10,evergreen,1);
    const auto picked=std::ranges::count_if(ui.formChoices,[](int choice){return choice>=0;});
    const float footer=b.y+b.h-55;
    rule(x,footer-9,w,outline);
    if(!ui.notice.empty()) {
        const auto line=wrap(ui.notice,11,w-178,1);
        if(!line.empty()) label(x,footer+11,line.front(),11,reddish,1);
    } else {
        const std::string state=open ? std::to_string(picked)+" selected  /  "+
            std::to_string(std::max(0,g.formAllowance()-g.filedForms()))+" available to file" :
            "The duty desk has closed registration.";
        label(x,footer+12,state,12,dark,1);
    }
    label(x,footer+31,escorted ? "The officer is waiting. Close the form to pass for now." :
        "The duty desk posts its decisions before midnight.",11,faded);
    if(open && picked>0) button({x+w-151,footer,151,36},"File work form",Command::FileWorkForm,0,false,true,true);
    const auto evaluations=g.workEvaluation();
    if(ui.formTab==1) {
        label(x,y+202,"Assessment from completed work and current practice",14,evergreen,1);
        label(x+8,y+232,"WORK FAMILY",10,faded,1);
        label(x+w*.37f,y+232,"PRACTICAL SKILL",10,faded,1);
        label(x+w*.66f,y+232,"SHIFT EXPERIENCE",10,faded,1);
        for(std::size_t i=0;i<evaluations.size();++i) {
            const auto& row=evaluations[i];
            const float rowY=y+243+float(i)*30;
            rect({x,rowY,w,27},i%2==0 ? white : ink(0xe8e8da));
            label(x+8,rowY+17,row.family,12,dark,1);
            label(x+w*.37f,rowY+17,row.skill,12,dark);
            label(x+w*.66f,rowY+17,row.experience,12,dark);
        }
        return;
    }
    std::vector<int> jobs;
    for(int i=0;i<g.workListingCount();++i) if(plan.work[i].start>=0) jobs.push_back(i);
    std::ranges::stable_sort(jobs,[&](int a,int bjob){return plan.work[a].start<plan.work[bjob].start;});
    const float listWidth=w*.45f, detail=x+listWidth+17, dw=x+w-detail;
    const int rows=std::max(3,int((footer-y-255)/37.f));
    const int pages=std::max(1,(int(jobs.size())+rows-1)/rows);
    const int page=std::clamp(ui.formPage,0,pages-1);
    label(x,y+202,"POSTED ASSIGNMENTS",11,evergreen,1);
    rule(x,y+210,listWidth,outline);
    for(int row=0;row<rows && page*rows+row<int(jobs.size());++row) {
        const int job=jobs[page*rows+row];
        const float rowY=y+215+row*37.f;
        const bool filed=g.workCrew(job,true).eliApplied;
        const bool selected=ui.formChoices[job]>=0;
        const auto how=g.workApplicationBarrier(job,ApplyMode::Standard);
        const bool available=open && how.empty() && !filed;
        const Rect inspect{x+31,rowY,listWidth-31,33};
        const auto active=bind(inspect,Command::FormJob,job);
        rect(inspect,ui.formJob==job ? soft : active ? ink(0xe9e9da) : white);
        Rect box{x+5,rowY+6,21,21};
        if(available || selected) bind(box,Command::FormChoice,job);
        rect(box,selected || filed ? evergreen : white);border(box,outline);
        if(selected || filed) {
            polygon({{box.x+4,box.y+10},{box.x+9,box.y+15},{box.x+9,box.y+18},{box.x+3,box.y+12}},pale);
            polygon({{box.x+8,box.y+14},{box.x+17,box.y+5},{box.x+18,box.y+7},{box.x+9,box.y+18}},pale);
        }
        label(inspect.x+5,rowY+13,g.assignmentTitle(job,plan),12,dark,1);
        const std::string hours=time(plan.work[job].start)+" - "+time(plan.work[job].end);
        label(inspect.x+5,rowY+28,hours,11,faded);
        if(filed) {
            const std::string_view status=g.applicationsDecided() ? g.booked(job,true) ? "Approved" : "Declined" : "Filed";
            label(x+listWidth-7-measure(status,10,1),rowY+28,status,10,evergreen,1);
        }
    }
    if(jobs.empty()) label(x,y+239,"No work is posted for tomorrow.",13,faded);
    if(pages>1) {
        const float pageY=footer-36;
        if(page>0) button({x,pageY,59,22},"Earlier",Command::FormPage,-1,false,true);
        if(page+1<pages) button({x+listWidth-59,pageY,59,22},"Later",Command::FormPage,1,false,true);
        label(x+listWidth*.5f-15,pageY+15,std::to_string(page+1)+" / "+std::to_string(pages),11,faded);
    }
    const int job=ui.formJob;
    if(job<0 || job>=g.workListingCount() || plan.work[job].start<0) {
        label(detail,y+235,"Select an assignment to read its duties.",13,faded);
        return;
    }
    rect({detail,y+187,dw,footer-y-204},ink(0xe9eee3));
    const float dx=detail+12, span=dw-24;
    auto text=[&](std::string_view words,float yy,float size,int face,Ink color) {
        for(const auto& line:wrap(words,size,span,face)) {
            label(dx,yy,line,size,color,face);
            yy+=15;
        }
        return yy;
    };
    float line=text(g.assignmentTitle(job,plan),y+210,17,1,evergreen);
    const int workplace=g.mapWorkRoom(job,day);
    const auto location=workplace>=0 ? g.prisonMap().rooms[workplace].name : jobInfo(g.jobAt(job)).room;
    line=text(time(plan.work[job].start)+" - "+time(plan.work[job].end)+"  /  "+location,line+4,12,1,faded);
    if(g.storageEnabled()) line=text("Up to "+std::to_string(3*g.assignmentRate(job))+" cr for completed work",line+2,12,1,faded);
    label(dx,line+7,"DUTIES",10,evergreen,1);
    line=text(g.workDuty(job,plan),line+25,12,0,dark);
    label(dx,line+5,"PREFERRED QUALIFICATIONS",10,evergreen,1);
    line=text(g.preferredQualification(job),line+23,12,0,dark);
    const auto& evaluation=evaluations[int(g.workFamily(job))];
    line=text(std::string(evaluation.skill)+"  /  "+std::string(evaluation.experience),line+6,11,1,faded);
    if(const auto reason=g.workApplicationBarrier(job,ApplyMode::Standard);
        open && !g.workCrew(job,true).eliApplied && !reason.empty())
        text(reason,line+2,11,1,reddish);
    if(ui.formChoices[job]>=0) {
        constexpr std::array modes{"Regular","Request favour","Offer payment"};
        const float option=(span-8)/3;
        for(int i=0;i<3;++i) button({dx+i*(option+4),footer-45,option,27},modes[i],Command::FormMethod,i,
            ui.formChoices[job]==i,true);
    }
}

void Interface::canteenMenu(const Game& g,const Screen& ui,Rect b) {
    const float x=b.x+24, y=b.y+75, w=b.w-48;
    const bool extras=ui.extrasMenu;
    const bool delivery=extras && g.storageEnabled();
    label(x,y+17,extras ? (delivery ? "Choose where your takeaway goes." : "Pack something for later.") :
        "Choose a main, a soup and a dessert. You can leave any course off the tray.",13,faded);
    constexpr std::array headings{"Mains","Soup","Desserts","Snacks"};
    if(delivery) deliveryChoice(ui,{x,y+29,w,25});
    const float menuY=y+(delivery ? 24 : 0);
    const int columns=extras ? 4 : 3;
    const float col=(w-(columns-1)*12)/columns;
    for(int course=0;course<columns;++course) {
        const float left=x+course*(col+12);
        label(left,menuY+61,headings[course],22,evergreen,2);
        rule(left,menuY+73,col,outline);
        const auto dishes=g.canteenDishes(course,extras);
        if(dishes.empty()) label(left,menuY+99,"Unavailable today",12,faded);
        for(int row=0;row<int(dishes.size());++row) {
            const auto id=dishes[row];
            const Rect item{left,menuY+86+row*58.f,col,49};
            const bool selected=!extras && ui.dishes[course]==id;
            const bool hover=bind(item,extras ? Command::Food : Command::SelectDish,(extras ? 2 : course)*64+id);
            round(item,5,selected ? ink(0xdce8df) : hover ? soft : white);
            const auto lines=wrap(foods[id].name,13,col-16,1);
            for(int i=0;i<std::min(2,int(lines.size()));++i) label(left+7,item.y+16+i*14,lines[i],13,dark,1);
            if(extras) label(left+7,item.y+43,std::to_string(foods[id].price)+" cr",10,evergreen,1);
            else if(selected) label(left+7,item.y+43,"On the tray",10,evergreen,1);
        }
    }
    const float bottom=b.y+b.h-72;
    rule(x,bottom-25,w,outline);
    if(!ui.notice.empty()) label(x,bottom-8,ui.notice,12,evergreen,1);
    if(!extras) {
        const auto dishes=std::ranges::count_if(ui.dishes,[](int item){return item>=0;});
        label(x,bottom+19,dishes ? std::to_string(dishes)+" on the tray" : "Your tray is empty",13,faded);
        button({x,bottom+28,118,27},"Leave the line",Command::Stop,0,false,true);
        if(dishes) button({x+w-156,bottom,156,37},"Collect tray",Command::CollectTray,0,false,true,true);
    }
}

void Interface::publicNotices(const Game& g,float width,float y) {
    struct Venue {PublicPlace place; const char* name; int symbol;};
    constexpr std::array places{Venue{PublicPlace::Dining,"Canteen",1},Venue{PublicPlace::Common,"Common",5},Venue{PublicPlace::Gym,"Gym",5},
        Venue{PublicPlace::Shop,"Shop",3},Venue{PublicPlace::Showers,"Showers",2},Venue{PublicPlace::Infirmary,"Infirmary",4}};
    float right=width-24;
    for(auto entry=places.rbegin();entry!=places.rend();++entry) if(g.facilityOpen(entry->place)) {
        const float box=measure(entry->name,11,1)+29;
        right-=box;
        round({right,y+1,box,23},5,ink(0x233735));
        icon(right+6,y+6,12,ink(0xadc5b7),entry->symbol);
        label(right+21,y+16,entry->name,11,pale,1);
        right-=5;
    }
    if(right<width-24) label(right-37,y+16,"Open",11,muted,1);
    else label(width-145,y+16,"Public areas closed",11,muted,1);
}

void Interface::panel(const Game& g,const Screen& ui,Rect room,bool ending) {
    const auto p=ending && ui.panel==Panel::None ? Panel::Report : ui.panel;
    if(p==Panel::None) return;
    const bool modern=g.operations() && !ui.legacyControls;
    const float width=modern ? std::min(p==Panel::WorkForm ? 828.f : 698.f,room.w-48) : room.w-44;
    float height=room.h-45;
    if(modern && p==Panel::People && ui.peopleTab==4) height=std::min(height,g.socialLife().enabled ? 487.f : 444.f);
    const Rect b{room.x+(room.w-width)*.5f,room.y+24+(room.h-45-height)*.56f,width,height};
    if(modern) {
        rect(room,ink(0x071118,.48f));
        bind(room,Command::None);
    }
    const float x=b.x+23,w=b.w-46;
    illustratedCard(b,paper,13);
    rule(b.x+18,b.y+6,b.w-36,ink(0xfff7dc));
    const char* title=p==Panel::Field ? std::array{"Crew meeting","Duty cards & crew","Offer a gift","Divide the haul","Field notebook","Field finds"}[ui.fieldPage] : p==Panel::PlanBoard ? "Operation board" : p==Panel::TeamLocker ? "Team locker" : p==Panel::WorkForm ? "Prison work application" : p==Panel::CanteenMenu ? (ui.extrasMenu ? "Canteen takeaway" : "Today's canteen menu") : p==Panel::Session ? "Session" : p==Panel::ShopCounter ? "Prison shop" : p==Panel::Locker ? (ui.lockerTab==4 ? "Prison clothing" : "Cell locker") :
        p==Panel::Bin ? "Waste and cleaning" : p==Panel::Object ? "Nearby object" : p==Panel::SaveMenu ? "Save session" : p==Panel::LoadMenu ? "Load session" :
        p==Panel::People ? "Conversations" : p==Panel::Sell ? "Sell from the cell" : p==Panel::Console ? "Developer console" : p==Panel::Health ? "Health report" : p==Panel::Log ? "Event Log" :
        p==Panel::Schedule ? "Canteen timetable" : p==Panel::Daily ? "Duty desk timetable" : p==Panel::Pantry ? "Pantry" : p==Panel::Help ? "Controls" : p==Panel::Market ? "Property & canteen" : p==Panel::Supplies ? "Consumable supplies" : p==Panel::Upgrades ? "Cell upgrades" : p==Panel::Progress ? "Progress" : p==Panel::Escape ? "Escape attempt" :
        (g.phase()==Phase::Executed ? "Execution report" : g.phase()==Phase::Dead ? "Death report" : g.phase()==Phase::Playing ? "Duty report" : g.phase()==Phase::Escaped ? "Escape report" : "Closing report");
    label(x,b.y+47,title,30,dark,2);
    bind(b,Command::None);
    if(!ending || p!=Panel::Report) button({b.x+b.w-102,b.y+20,80,32},"Close",Command::ClosePanel,0,false,true);
    else if(p==Panel::Report) button({b.x+b.w-127,b.y+20,105,32},"Save report",Command::Export,0,false,true);
    rule(x,b.y+61,w,outline);
    if(p==Panel::WorkForm) {workForm(g,ui,b);return;}
    if(p==Panel::CanteenMenu) {canteenMenu(g,ui,b);return;}
    if(p==Panel::Field) {fieldPanel(g,ui,b);return;}
    if(p==Panel::PlanBoard || p==Panel::TeamLocker) {planBoard(g,ui,b);return;}
    if(p==Panel::Session) {
        float y=b.y+82;
        const auto row=[&](std::string_view title,Command command) {
            button({x,y,w,37},title,command,0,false,true);
            y+=46;
        };
        if(g.phase()!=Phase::Ready) row("Save session",Command::Save);
        row("Load session",Command::Load);
        if(g.phase()!=Phase::Ready) row("Event log",Command::Log);
        row("Controls",Command::Help);
        row(ui.cameraClose ? "Wide camera" : "Close camera",Command::CloseCamera);
        row("Reset camera",Command::OrbitHome);
        toggle({x,y,w* .49f,33},"Reduce motion",Command::Motion,0,ui.reduced);
        if(ui.audioAvailable) toggle({x+w*.51f,y,w*.49f,33},"Voices and effects",Command::Sound,0,!ui.muted);
        toggle({x,y+41,w,31},"Background music (F8)",Command::Music,0,!ui.musicMuted);
        return;
    }
    if(p==Panel::ShopCounter) {if(g.shopping()) shop(g,ui,{b.x+4,b.y-1,b.w-8,b.h});return;}
    if(p==Panel::Locker) {lockerPanel(g,ui,b);return;}
    if(p==Panel::Daily && g.operations()) {timetablePaper(g,ui,b);return;}
    if(p==Panel::Bin) {
        label(x,b.y+99,"Rubbish waiting on surfaces / "+std::to_string(g.wasteCount(0)),15,dark,1);
        label(x,b.y+127,"Rubbish in the bin or with collectors / "+std::to_string(g.wasteCount(1)),14,faded);
        if(g.wetFloor() || g.wasteCount(2)) label(x,b.y+154,"The floor needs cleaning.",14,reddish);
        button({x,b.y+180,w,35},"Use the bin",Command::HomeAction,65536*int(HomeAction::BinWaste),false,true,true);
        if(g.wasteCount(0)) button({x,b.y+222,w,34},"Leave the rubbish on the floor",Command::HomeAction,65536*int(HomeAction::DropWaste),false,true);
        if(g.wetFloor() || g.wasteCount(2)) button({x,b.y+265,w,33},"Clean the floor",Command::HomeAction,65536*int(HomeAction::CleanSpill),false,true);
        return;
    }
    if(p==Panel::Object) {
        const auto item=g.sceneLoot(ui.objectItem);
        if(item) {
            label(x,b.y+105,lootName(item),19,dark,1);
            label(x,b.y+139,"It belongs to the prison. Taking it carries a risk.",14,faded);
            if(g.mayTake(ui.objectItem)) button({x,b.y+171,w,36},"Risk taking it",Command::TheftStart,ui.objectItem,false,true,true);
        } else label(x,b.y+111,"The object is no longer here.",15,faded);
        return;
    }
    if(p==Panel::People) {
        if(seenPeopleTab_!=ui.peopleTab || seenActor_!=ui.inmate) {
            seenPeopleTab_=ui.peopleTab;seenActor_=ui.inmate;topicAt_=uiSeconds_;
        }
        auto first=vertices_->size();
        peoplePanel(g,ui,b);
        if(!ui.reduced) {
            const float alpha=mix(.60f,1.f,smooth((uiSeconds_-topicAt_)/.16f));
            for(auto i=first;i<vertices_->size();++i) (*vertices_)[i].ink.a*=alpha;
        }
        return;
    }
    if(p==Panel::Sell) {salePanel(g,ui,b);return;}
    if(p==Panel::SaveMenu || p==Panel::LoadMenu) {
        const bool saving=p==Panel::SaveMenu;
        float y=b.y+75;
        for(int i=saving ? 1 : 0;i<8;++i) {
            if(i==7 && (saving || ui.saveSlots[i].empty())) continue;
            std::string row=i==0 ? "Autosave" : i==7 ? "Earlier save" : "Slot "+std::to_string(i);
            row+="  /  "+(ui.saveSlots[i].empty() ? std::string("Empty") : ui.saveSlots[i]);
            if(saving && ui.confirmSave==i) row="Overwrite   /   "+row;
            if(!saving && ui.saveSlots[i].empty()) label(x+9,y+21,row,13,faded);
            else button({x,y,w,33},row,saving ? Command::SaveSlot : Command::LoadSlot,i,false,true,saving && ui.confirmSave==i);
            y+=40;
        }
        if(saving && ui.confirmSave>0) label(x,b.y+b.h-20,"Select the same slot again to replace it.",13,reddish);
        return;
    }
    if(p==Panel::Console) {
        const auto prompt=ui.consoleInput.empty() ? std::string("/help") : ui.consoleInput+"|";
        rect({x,b.y+75,w-69,32},white);border({x,b.y+75,w-69,32},outline);
        const auto displayed=wrap(prompt,13,w-84);
        if(!displayed.empty()) label(x+8,b.y+96,displayed.back(),13,dark,1);
        button({x+w-61,b.y+75,61,32},"Run",Command::ConsoleRun,0,false,true,true);
        const auto end=b.y+b.h-18;
        const auto maxRows=std::max(1,int((end-b.y-121)/17.f));
        std::vector<std::string> rows;
        for(const auto& line:ui.consoleLines) for(const auto& part:wrap(line,12,w))
            rows.push_back(part);
        const int first=std::clamp(ui.scroll,0,std::max(0,int(rows.size())-maxRows));
        for(int i=first;i<int(rows.size()) && i<first+maxRows;++i) label(x,b.y+131+17.f*(i-first),rows[i],12,dark);
        return;
    }
    if(p==Panel::Pantry) {
        std::vector<int> stock;
        for(int i=0;i<foodCount;++i) if(g.packedFood(i)) stock.push_back(i);
        if(stock.empty()) label(x,b.y+101,"The pantry is empty. Pack paid food at the dining hall or shop.",15,faded);
        const int pages=std::max(1,(int(stock.size())+5)/6);
        const auto page=std::clamp(ui.foodPage,0,pages-1);
        for(int i=0;i<6 && page*6+i<int(stock.size());++i) {
            const auto id=stock[page*6+i];
            const Rect card{x,b.y+85+i*43.f,w,36};
            button(card,std::string(foods[id].name)+" / "+std::to_string(g.packedFood(id)),Command::Food,3*64+id,false,true);
        }
        if(page>0) button({x,b.y+b.h-48,65,28},"Prev",Command::ShopPage,-1,false,true);
        if(page+1<pages) button({x+w-65,b.y+b.h-48,65,28},"Next",Command::ShopPage,1,false,true);
        return;
    }
    if(p==Panel::Daily) {
        const auto day=std::max<Tick>(0,ui.reviewDay);
        const auto plan=g.dailyPlan(day);
        std::istringstream notice(g.dailyNotice(day));
        std::string title, text;
        std::getline(notice,title);std::getline(notice,text);
        label(x,b.y+87,title,15,evergreen,1);
        if(ui.noticePause) label(x+w-94,b.y+87,"Time paused",13,evergreen,1);
        else if(day==g.calendarDay() && g.sharedServicesSuspended())
            label(x+w-158,b.y+87,"Movements suspended",13,reddish,1);
        float yy=b.y+108;
        for(const auto& row:wrap(text,13,w)) {label(x,yy,row,13,dark);yy+=18;}
        const auto time=[](int m) {
            return (m/60<10 ? std::string("0") : "")+std::to_string(m/60)+":"+(m%60<10 ? "0" : "")+std::to_string(m%60);
        };
        const auto range=[&](TimeWindow window) {
            if(day==g.calendarDay() && g.sharedServicesSuspended()) return std::string("Suspended");
            return window ? time(window.open)+" to "+time(window.close) : std::string("Closed");
        };
        yy+=13;
        constexpr std::array services{"Breakfast","Lunch","Dinner"};
        for(unsigned i=0;i<plan.meals.size();++i)
            label(x,yy+19*i,std::string(services[i])+" / "+range(plan.meals[i]),13,dark,1);
        label(x+w*.49f,yy,"Shop / "+range(plan.shop),13,dark,1);
        label(x+w*.49f,yy+19,"Common area / "+range(plan.common),13,dark,1);
        yy+=65;
        if(g.phase()==Phase::Playing) {
            button({x,yy,80,25},"Today",Command::DayReview,0,day==g.calendarDay(),true);
            if(g.planPosted()>g.calendarDay()) button({x+86,yy,98,25},"Tomorrow",Command::DayReview,1,day!=g.calendarDay(),true);
        }
        yy+=44;
        const bool tomorrow=day==g.calendarDay()+1;
        if(day==0) label(x,yy,"Intake day. The first work bookings open this evening.",13,faded);
        if(day>0) {
            label(x,yy,"Work / "+std::to_string(g.planningSlots())+" booking slot(s)",13,evergreen,1);
            const int page=std::clamp(ui.bookingPage,0,3), total=facilityJobs;
            const float end=b.y+b.h-49;
            const float pitch=std::clamp((end-yy-10)/4,20.f,30.f);
            for(int j=0;j<4;++j) {
                const int i=page*4+j;
                if(i>=total) break;
                const auto a=i<int(jobs.size()) ? jobs[i] : premiumJobs[i-jobs.size()];
                const auto slot=plan.work[i];
                const float top=yy+12+j*pitch;
                const Rect row{x,top,w,pitch-3};
                const bool available=tomorrow && g.bookingBarrier(i).empty();
                const bool hot=tomorrow && bind(row,Command::Book,i);
                illustratedCard(row,hot ? soft : white,6);
                label(x+6,top+17,info(a).label,12,available ? dark : faded,1);
                const std::string timing=slot.start<0 ? "Closed" : time(slot.start)+" / "+time(slot.end);
                const auto status=(g.booked(i,tomorrow) ? std::string("Booked  /  ") : "")+timing;
                label(x+w-7-measure(status,11,1),top+17,status,11,g.booked(i,tomorrow) ? evergreen : faded,1);
            }
            if(page>0) button({x,b.y+b.h-40,65,26},"Prev",Command::DailyPage,-1,false,true);
            if(page<3) button({x+w-65,b.y+b.h-40,65,26},"Next",Command::DailyPage,1,false,true);
        }
        return;
    }
    if(p==Panel::Schedule) {
        float y=b.y+91;
        for(const auto& row:wrap(g.shopSchedule(),15,w-18)) {
            label(x,y,row,15,row.ends_with("Today") ? evergreen : dark,row.ends_with("Today") ? 1 : 0);
            y+=24;
        }
        const auto reason=g.shopBarrier();
        if(g.phase()==Phase::Playing) {
            label(x,y+12,reason.empty() ? "Counter open now." : reason,14,reason.empty() ? evergreen : faded);
            if(reason.empty() && g.marketStage()==MarketStage::Away)
                button({x,y+28,182,40},"Visit canteen",Command::ShopEnter,0,false,true,true);
        }
        return;
    }
    if(p==Panel::Progress) {
        label(x,b.y+91,progressName(g.progressLevel()),19,evergreen,2);
        if(g.enterprise()) {
            const auto message="Expectations "+std::to_string(g.expectations())+" / 7";
            label(x+w-measure(message,13,1),b.y+91,message,13,reddish,1);
        }
        float y=b.y+119;
        for(const auto& line:wrap(g.progressHint(),14,w)) {label(x,y,line,14,dark);y+=20;}
        constexpr const char* details[]={
            "Food, water, bed, washing, reading and short walks.",
            "More personal care, leisure and the first paid assignments.",
            "Writing, exercise choices, repairs and more workshop jobs.",
            "Specialist tasks, all personal items and more work.",
            "The remaining assignments are listed."
        };
        constexpr const char* scheduled[]={"Admission / Essential care", "After 1h 30m / First paid assignments",
            "After 6h / More leisure and workshop options", "After 12h / Specialist tasks and shifts", "After 25h / Remaining assignments"};
        for(int level=0;level<5;++level) {
            y+=22; label(x,y,g.renovations() ? scheduled[level] : progressName(level),14,level<=g.progressLevel() ? evergreen : faded,1);
            if(g.renovations()) continue;
            y+=18;
            for(const auto& line:wrap(details[level],13,w)) {label(x,y,line,13,faded);y+=17;}
        }
        return;
    }
    if(p==Panel::Market || p==Panel::Supplies || p==Panel::Upgrades) {
        if(g.progressive()) {
            button({x,b.y+73,105,28},"Property",Command::Market,0,p==Panel::Market,true);
            button({x+113,b.y+73,105,28},"Supplies",Command::Supplies,0,p==Panel::Supplies,true);
            if(g.renovations()) button({x+226,b.y+73,116,28},"Cell upgrades",Command::Upgrades,0,p==Panel::Upgrades,true);
        }
        if(p==Panel::Upgrades) {
            label(x,b.y+124,std::to_string(g.credits())+" credits available. Fittings stay for this sentence.",13,faded);
            const float rowHeight=std::min(53.f,(b.h-146)/5.f);
            for(int i=0;i<5;++i) {
                const auto& upgrade=cellUpgrades[i];
                const Rect row{x,b.y+139+i*rowHeight,w,rowHeight-4};
                const bool owned=g.installed(CellUpgrade(i));
                const bool hot=bind(row,Command::Install,i);
                illustratedCard(row,hot ? soft : white,6);
                label(x+10,row.y+16,upgrade.name,15,dark,1);
                const std::string fee=owned ? "Installed" : "Install / "+std::to_string(upgrade.price)+" cr";
                label(x+w-10-measure(fee,12,1),row.y+16,fee,12,g.upgradeBarrier(i).empty() || owned ? evergreen : faded,1);
                for(const auto& line:wrap(upgrade.effect,11,w-20,1)) label(x+10,row.y+31,line,11,faded);
            }
            return;
        }
        if(p==Panel::Supplies) {
            const float tile=(w-12)/2;
            label(x,b.y+127,"Basic supplies are issued at admission and replenished at midnight.",13,faded);
            for(int i=0;i<int(supplies.size());++i) {
                const auto& supply=supplies[i];
                const float left=x+(i%2)*(tile+12), y=b.y+142+(i/2)*47.f;
                const Rect row{left,y,tile,42};
                const bool hot=bind(row,Command::BuySupply,i);
                illustratedCard(row,hot ? soft : white,6);
                label(left+10,y+17,supply.name,14,dark,1);
                label(left+10,y+34,std::to_string(g.supplyStock(i))+" available",11,faded);
                const auto price=std::to_string(supply.price)+" cr / 2";
                label(left+tile-measure(price,12)-10,y+32,price,12,evergreen);
            }
            return;
        }
    }
    if(p==Panel::Market) {
        const float base=g.progressive() ? 44.f : 0.f;
        label(x,b.y+87+base,"Account: "+std::to_string(g.credits())+" credits. Consumables come in pairs.",14,faded);
        const float cell=(w-10)/2, stride=std::min(53.f,(b.h-110-base)/6);
        for(int i=0;i<12;++i) {
            const float xx=x+(i%2)*(cell+10), yy=b.y+104+base+(i/2)*stride;
            Rect card{xx,yy,cell,stride-4};
            const bool owned=g.stock(i)>0 && !properties[i].consumed;
            const bool locked=!g.canBuyProperty(i);
            const bool enabled=!locked && !owned && g.credits()>=properties[i].price;
            const bool hot=bind(card,Command::Buy,i);
            illustratedCard(card,hot ? soft : white,6);
            label(xx+8,yy+17,properties[i].name,14,dark,1);
            label(xx+8,yy+33,properties[i].use,11,faded);
            std::string price=locked ? std::string(progressName(propertyLevel(i))) : owned ? "Owned" : std::to_string(properties[i].price)+" cr";
            if(properties[i].consumed && !locked) price+=" / "+std::to_string(g.stock(i))+" held";
            label(xx+cell-8-measure(price,11,1),yy+16,price,11,enabled ? evergreen : faded,1);
        }
        return;
    }
    if(p==Panel::Escape) {
        float yy=b.y+90;
        const auto message=g.escapeRoute()>=0 ? std::string("An attempt is in progress.") : g.escapeBarrier();
        std::string rules=g.deathSentence() ? "Escape must succeed before "+timestamp(g.sentenceSteps(),g.minuteSteps())+". A failed bid leaves that date in force." :
            "An escape ends the sentence in victory. A failed bid adds time. Police may use lethal force.";
        for(const auto& l:wrap(message.empty() ? rules+(ui.legacyControls ? " An attempt takes at least 12 game minutes." : " Collect all three seals and reach the exit.") : message,16,w-8)) {
            label(x,yy,l,16,dark);yy+=24;
        }
        if(!message.empty()) return;
        constexpr const char* detail[]={"A quiet bid alone. Failure adds 2 to 5 days.","A collective bid. Failure adds 3 to 6 days.",
            "Risk lethal violence. Eli or an officer may die. Failure adds 7 to 10 days."};
        for(int i=0;i<3;++i) {
            button({x,yy+9,w,29},std::string(escapeNames[i])+(ui.legacyControls ? "  /  "+std::to_string(g.escapeChance(i))+"% success" : ""),Command::Route,i,ui.route==i,true);
            yy+=56;
            constexpr const char* capitalDetail[]={"A solitary bid. Eli can press on or return to custody.",
                "A group bid. Eli can stay with the others or part ways.","A confrontation can end in lethal force. Eli or an officer may die."};
            label(x,yy,!ui.legacyControls ? g.kitDescription(i) : g.deathSentence() ? capitalDetail[i] : detail[i],12,faded);yy+=9;
        }
        if(ui.route>=0) button({x,b.y+b.h-54,w,37},"Commit to "+std::string(escapeNames[ui.route]),Command::Commit,0,false,true,true);
        return;
    }
    if(p==Panel::Help) {
        const std::pair<const char*,const char*> bindings[]={
            {"Space","Pause or resume care."},{"1 / 2 / 4","Change simulation speed."},
            {"Right drag","Orbit inside the room viewport."},{"Mouse wheel","Zoom the room or scroll a report."},
            {"C / R","Toggle close-up or reset the camera."},{"M","Toggle reduced motion."},
            {"L","Open the event log."},{"~","Open the developer console."},{"Tab / Enter","Focus and activate a control."},
            {"Ctrl+S / Ctrl+O","Save or load a sentence."},{"F12","Capture the current frame."}
        };
        float y=b.y+86;
        if(modern) {
            label(x,y,"Scene dots",13,evergreen,1);label(x+132,y,"Hover for actions. Click to keep the menu open.",14,dark);y+=25;
            label(x,y,"Esc",13,evergreen,1);label(x+132,y,"Dismiss the current menu or sheet.",14,dark);y+=25;
        }
        for(auto [key,description]:bindings) {
            label(x,y,key,13,evergreen,1); label(x+132,y,description,14,dark); y+=25;
        }
        return;
    }
    float bodyY=b.y+86;
    std::vector<std::string> lines;
    if(p==Panel::Health) {
        const auto condition=g.medicalCondition();
        rect({x,b.y+73,w,49},soft);
        label(x+11,b.y+91,"CURRENT CONDITION",10,faded,1);
        label(x+11,b.y+112,condition,17,condition=="Stable" ? evergreen : reddish,1);
        if(!g.operations()) {
            const auto health="Health "+std::to_string(g.health()>0 ? std::max(1,g.health()/100) : 0)+"%";
            label(x+w-12-measure(health,15,1),b.y+105,health,15,dark,1);
        }
        bodyY=b.y+146;
        lines=wrap(g.medicalReport(),15,w-28);
    } else if(p==Panel::Report) {
        auto report=g.report();
        auto body=report.find('\n');
        lines=wrap(body==report.npos ? report : report.substr(body+1),15,w-30);
    }
    else {
        for(auto it=g.events().begin();it!=g.events().end();++it) {
            auto paragraphs=wrap(timestamp(it->tick,g.minuteSteps())+"  /  "+g.eventText(*it),15,w-32);
            lines.insert(lines.end(),paragraphs.begin(),paragraphs.end());
        }
        if(lines.empty()) lines.emplace_back("The sentence has not begun.");
    }
    const int visible=std::max(1,static_cast<int>((b.y+b.h-bodyY-24)/21)+1);
    const int maxScroll=std::max(0,static_cast<int>(lines.size())-visible);
    const int first=std::clamp(ui.scroll,0,maxScroll);
    for(int i=0;i<visible && first+i<static_cast<int>(lines.size());++i) {
        const auto& row=lines[static_cast<std::size_t>(first+i)];
        const bool heading=p==Panel::Health && (row=="What Eli needs next" || row=="Staff findings and care" ||
            row=="Other readings" || row.starts_with("Live readings / "));
        label(x,bodyY+i*21.f,row,15,heading ? evergreen : dark,heading ? 1 : 0);
    }
    if(maxScroll) {
        const float slide=b.y+b.h-bodyY-21, t=static_cast<float>(visible)/lines.size();
        rect({b.x+b.w-20,bodyY-15,4,slide},outline);
        rect({b.x+b.w-20,bodyY-15+slide*(1-t)*first/maxScroll,4,slide*t},evergreen);
        label(x,b.y+b.h-12,"Scroll for more",11,faded);
    }
}

void Interface::sceneStatus(const Game& g,const Screen& ui,Rect room) {
    const bool transit=g.exitSceneProgress()<1.f || g.marketStage()==MarketStage::Entering ||
        g.marketStage()==MarketStage::Leaving || (g.shift().job!=Action::Count && !g.atWork());
    const auto registration=g.registrationRound().stage;
    auto status=registration==RegistrationStage::Approaching ? std::string("Registration officer at the door") :
        registration==RegistrationStage::Waiting ? std::string("Work registration / Clock paused") :
        g.workCall().job>=0 ? std::string("An officer is here for the shift") :
        transit ? std::string("Walking the corridor") :
        g.needsDiningTable() ? std::string("Choose a table") :
        g.visit().clinic!=ClinicCare::None ? std::string(clinicName(g.visit().clinic)) :
        g.visit().stage!=Stage::Idle ? visitStatus(g.visit().stage) :
        g.mealQueued() ? "Waiting in the meal line" : g.mealReady() ? "Ready at the serving counter" :
        g.diningPlate()>=0 ? "Eating "+std::string(foods[g.diningPlate()].name) :
        g.atWork() ? workPrompt(g.shift()) :
        g.current().request.id ? std::string(info(g.current().request.action).label) : "";
    if(g.encounters().trainingEnd) status=g.tick()<g.encounters().trainingStart ? "Waiting for the gym station" : "Training";
    if(!g.actionQueue().empty()) {
        if(!status.empty()) status+="  /  ";
        status+=std::to_string(g.actionQueue().size())+" queued";
    }
    if(!status.empty()) {
        const float bw=std::min(room.w-28.f,measure(status,13,1)+30);
        const auto fit=wrap(status,13,bw-24,1);
        round({room.x+13,room.y+room.h-43,bw,30},8,ink(0x101c22,.90f));
        if(!fit.empty()) label(room.x+25,room.y+room.h-23,fit.front(),13,pale,1);
    }
    const float y=room.y+room.h+9;
    const Rect strip{room.x,y,room.w,65};
    illustratedCard(strip,ink(0x38494c),11);
    const auto& sub=g.subtitle();
    const bool speaks=!sub.words.empty() && g.tick()<sub.expires;
    const auto name=speaks ? sub.speaker : std::string("Around Eli");
    int speaker=-1;
    for(int actor:g.scenePeople()) if(name==g.personName(actor)) {speaker=actor;break;}
    round({room.x+7,y+6,50,53},8,ink(0xa8bbaa));
    if(speaker>=0 || (speaks && name=="Eli")) portrait(room.x+31,y+56,.269f,speaker,speaks,ui.reduced,&g);
    else icon(room.x+19,y+20,25,ink(0x3b514f),0);
    label(room.x+69,y+21,name,11,ink(0xf1be89),1);
    const auto context=!ui.notice.empty() ? ui.notice : speaks ? sub.words : g.roomDescription();
    const auto words=wrap(context,16,room.w-88,3);
    for(std::size_t i=0;i<std::min<std::size_t>(2,words.size());++i)
        label(room.x+69,y+42+17*i,words[i],16,pale,3);
}

void Interface::compose(Frame& frame,const Game& g,const Screen& ui,int wi,int he,
                        float mouseX,float mouseY,float endingTime,bool hasSave) {
    if(wi<=0 || he<=0) return;
    auto frameTime=std::chrono::steady_clock::now();
    uiDelta_=std::clamp(std::chrono::duration<float>(frameTime-lastFrame_).count(),0.f,.1f);
    lastFrame_=frameTime;uiSeconds_+=uiDelta_;still_=ui.reduced;
    scale_=std::min({1.30f,wi/1100.f,he/790.f});
    const float w=wi/scale_,h=he/scale_;
    controls_.clear(); frame.ui.clear(); vertices_=&frame.ui;textClip_.reset();
    galleryCrewBounds_={};galleryCrewMaxOffset_=0;storageBounds_={};storageMaxOffset_={};
    mouseX_=mouseX/scale_; mouseY_=mouseY/scale_; focus_=ui.focus;
    if(ui.panel==Panel::Tutorial) {
        frame.viewport={0,0,float(wi),float(he)};
        tutorial(ui,{0,0,w,h});
        return;
    }
    const float rw=std::clamp(w*.29f,335.f,390.f);
    const bool modern=g.operations() && !ui.legacyControls && g.phase()==Phase::Playing;
    const Rect rail{w-28-rw,108,rw,h-160};
    const Rect room=modern ? Rect{24,76,w-48,h-196} : Rect{28,108,rail.x-47,h-259};
    frame.viewport={room.x*scale_,room.y*scale_,room.w*scale_,room.h*scale_};
    if(modern) {
        rect({0,64,w,12},ink(0x292c38));
        rect({0,76,room.x,room.h},ink(0x292c38));
        rect({room.x+room.w,76,room.x,room.h},ink(0x292c38));
        rect({0,room.y+room.h,w,h-room.y-room.h},ink(0x292c38));
    } else {
    rect({0,87,room.x, h-87},night);
    rect({room.x,87,w-room.x,21},night);
    rect({room.x+room.w,108,w-(room.x+room.w),h-108},night);
    rect({0,room.y+room.h,w,h-(room.y+room.h)},night);
    }
    border(room,line);
    header(g,ui,w);
    const bool ended=isTerminal(g.phase());
    const bool showEnding=ended && (ui.reduced || endingTime>=4.9f || ui.panel!=Panel::None);
    if(!modern) rect({room.x+13,room.y+13,135,29},ink(0x172621,.89f));
    if(!modern) point(room.x+27,room.y+27,3,ui.paused ? muted : gold);
    std::string location="ELI'S ROOM";
    if(g.escapeRoute()>=0) location="COURTYARD";
    if(g.marketStage()!=MarketStage::Away) location=g.shopping() ? (g.communal() ? "PRISON SHOP" : "CANTEEN") : "IN TRANSIT";
    if(g.confined()) location="HOLDING BOOTH";
    if(g.publicPlace()==PublicPlace::Dining) location="DINING HALL";
    if(g.publicPlace()==PublicPlace::Common) location="COMMON AREA";
    if(g.inCorner()) location="QUIET CORNER";
    if(g.publicPlace()==PublicPlace::Gym) location="GYM";
    if(g.publicPlace()==PublicPlace::Showers) location="SHOWER BLOCK";
    if(g.publicPlace()==PublicPlace::Infirmary) location="INFIRMARY";
    if(g.exitSceneProgress()<1.f) location=g.travelDestination()==PublicPlace::Cell ? "RETURNING TO THE CELL" : "CORRIDOR";
    if(g.operations() && g.phase()==Phase::Executed && !showEnding) location="FINAL ESCORT";
    if(!g.confined() && g.shift().job!=Action::Count && g.phase()!=Phase::Executed) {
        location=g.expanded() && !g.atWork() ? "IN TRANSIT" : jobInfo(g.shift().job).room;
        for(auto& c:location) if(c>='a' && c<='z') c=char(c-'a'+'A');
    }
    if(!g.confined() && (g.exitSceneProgress()>=1 || g.atWork()))
        if(const int site=g.mapSceneRoom();site>=0) location=g.prisonMap().rooms[site].name;
    if(modern) {
        const auto stamp=ui.noticePause ? std::string("NOTICE / PAUSED") : ui.paused ? "PAUSED / "+location : location;
        const auto width=measure(stamp,11,1)+39;
        round({room.x+13,room.y+12,width,27},8,ink(0x132025,.91f));
        point(room.x+27,room.y+25.5f,2.7f,gold);
        label(room.x+36,room.y+29,stamp,11,pale,1);
        auto funds=std::to_string(g.credits())+" cr";
        const auto fw=measure(funds,13,1)+24;
        round({room.x+room.w-fw-13,room.y+12,fw,27},8,ink(0x132025,.91f));
        label(room.x+room.w-fw-1,room.y+30,funds,13,pale,1);
    } else {
    label(room.x+38,room.y+31,ui.noticePause ? "NOTICE / PAUSED" : ui.paused ? "PAUSED" : location,10,pale,1);
    button({room.x+room.w-177,room.y+13,83,29},ui.cameraClose ? "Wide view" : "Close-up",Command::CloseCamera,0,ui.cameraClose);
    button({room.x+room.w-85,room.y+13,72,29},"Reset view",Command::OrbitHome,0);
    if(g.phase()==Phase::Playing && g.shift().job==Action::Count && g.escapeRoute()<0 && g.marketStage()==MarketStage::Away && g.publicPlace()==PublicPlace::Cell && !g.confined() && g.exitSceneProgress()>=1.f) {
        const int count=g.expanded() ? int(roomSwitchNames.size()) : 3;
        for(int i=0;i<count;++i) {
            const Rect sw{room.x+14+(i%4)*127.f,room.y+room.h-42-((count>3 && i<4) ? 34 : 0),121,30};
            if(g.progressive() && roomSwitchLevel(i)>g.progressLevel()) {
                rect(sw,coal); label(sw.x+7,sw.y+19,std::string(roomSwitchNames[i])+" locked",11,muted);
            } else toggle(sw,roomSwitchNames[i],Command::Switch,i,g.switchOn(i));
        }
    }
    }
    if(!g.prisonMap().outside) {
        if(modern) sceneStatus(g,ui,room);
        else notes(g,ui,room);
    }
    if(g.phase()==Phase::Ready) intake(g,ui,rail,hasSave);
    else if(ended) {
        rect(rail,paper); rect({rail.x,rail.y,rail.w,4},gold);
        const float sx=rail.x+23, sw=rail.w-46;
        const bool win=g.phase()==Phase::Escaped || g.phase()==Phase::Released;
        label(sx,rail.y+44,win ? "SENTENCE COMPLETE" : "DUTY RECORD",11,faded,1);
        label(sx,rail.y+91,g.phase()==Phase::Executed ? (g.operations() && !showEnding ? "Final escort" : "Eli was executed") : g.phase()==Phase::Escaped ? "Eli escaped" : win ? "Eli was released" : "Eli has died",29,dark,2);
        float y=rail.y+127;
        std::string words=g.operations() && g.phase()==Phase::Executed && !showEnding ? "Officers escort Eli down the corridor." : g.conditionWords();
        if(!win) {
            switch(g.finalState().death) {
                case Death::Approaching: words="Help was on the way when Eli stopped responding."; break;
                case Death::Bedside: words="Medical staff were at the bedside when Eli stopped responding."; break;
                case Death::Resting: words="Eli stopped responding while he was resting."; break;
                default: break;
            }
        }
        for(const auto& line:wrap(words,16,sw)) {
            label(sx,y,line,16,faded); y+=22;
        }
        if(showEnding) {
            button({sx,y+26,sw,42},"Read report",Command::Report,0,ui.panel!=Panel::Log,true);
            button({sx,y+78,sw,38},"Event Log",Command::Log,0,ui.panel==Panel::Log,true);
        }
        button({sx,rail.y+rail.h-61,sw,39},"New Sentence",Command::Restart,0,false,true);
    } else if(!modern) care(g,ui,rail);
    if(modern && (ui.panel==Panel::None || ui.panel==Panel::GalleryHelp || ui.panel==Panel::GalleryPack || ui.panel==Panel::Storage) && (g.encounters().maze || g.encounters().duel>=0)) {
        controls_.clear();arcadePanel(g,ui,room);
        button({w-102,17,78,32},"Session",Command::SessionMenu,0,false);
        if(ui.panel==Panel::Storage) storagePanel(g,ui,room);
        else if(ui.panel==Panel::GalleryPack) galleryInventory(g,ui,room);
        else if(ui.panel==Panel::GalleryHelp) galleryHelp(g,room);
        else if(g.encounters().maze && g.encounters().duel>=0 && g.field().clock.motion.enabled)
            button({room.x+room.w-168,room.y+20,148,28},"Help",Command::GalleryHelp,0);
        if(g.prisonMap().outside && ui.panel==Panel::None) {
            galleryTelevision(g,ui,{room.x+room.w-172,room.y+24,162,102});
            if(g.encounters().duel>=0) galleryTelevision(g,ui,{room.x+room.w-172,room.y+139,162,86},g.encounters().duel);
        }
        return;
    }
    if(modern && g.prisonMap().outside) {
        controls_.clear();prisonMapPanel(g,ui,room);
        const Rect status{room.x,room.y+room.h+12,room.w,54};
        illustratedCard(status,ink(0x3b514f),8);
        label(status.x+14,status.y+17,"CORRIDORS",10,gold,1);
        const auto context=wrap(g.prisonMap().line,14,status.w-28,3);
        for(std::size_t i=0;i<std::min<std::size_t>(2,context.size());++i)
            label(status.x+14,status.y+35+15*i,context[i],14,pale,3);
        button({w-102,17,78,32},"Session",Command::SessionMenu,0);
        if(ui.panel==Panel::Storage) storagePanel(g,ui,room);
        else if(ui.panel==Panel::GalleryPack) galleryInventory(g,ui,room);
        else if(ui.panel==Panel::GalleryHelp) prisonMapHelp(room);
        else if(ui.panel!=Panel::None) {
            panel(g,ui,room,false);
            if(ui.panel==Panel::People) {
                galleryTelevision(g,ui,{room.x+room.w-169,room.y+35,158,102});
                if(ui.inmate>=0 && ui.inmate<actorCount)
                    galleryTelevision(g,ui,{room.x+room.w-169,room.y+150,158,77},ui.inmate);
            }
        }
        return;
    }
    if(modern && ui.panel==Panel::None && (g.theft().item>=0 || g.escapeRoute()>=0)) {
        const Rect challenge{room.x+room.w-325,room.y+56,311,std::min(433.f,room.h-65)};
        round(challenge,12,paper);
        bind(challenge,Command::None);
        if(g.theft().item>=0) theftOptions(g,challenge.x+16,challenge.y,challenge.w-32);
        else care(g,ui,challenge);
    }
    const float fy=h-35;
    if(g.phase()==Phase::Playing && ui.popupOpen()) {
        round({28,fy,91,25},4,ink(0x293b3b));
        label(38,fy+17,"Clock paused",12,gold,1);
    } else button({28,fy,91,25},ui.paused ? "Resume" : "Pause",Command::Pause,0,ui.paused);
    for(int i=0;i<3;++i) {
        const int n=1<<i;
        button({129+i*44.f,fy,38,25},std::to_string(n)+"x",Command::Speed,n,ui.speed==n);
    }
    button({260,fy,47,25},"16x",Command::Speed,16,ui.speed==16);
    if(!modern && ui.audioAvailable) toggle({w-266,fy,95,25},"Sound",Command::Sound,0,!ui.muted);
    if(!modern) toggle({w-161,fy,133,25},"Reduce motion",Command::Motion,0,ui.reduced);
    if(modern) {
        label(319,fy+17,g.refinedServices() ? "Hover over dots for actions" : "Dots open actions   /   Right-drag to orbit   /   Scroll to zoom",12,muted);
        if(g.refinedServices()) publicNotices(g,w,fy);
    }
    else if(!ui.notice.empty()) {
        auto fit=wrap(ui.notice,12,w-605,1);
        if(!fit.empty()) label(319,fy+17,fit.front(),12,gold,1);
    }
    else label(319,fy+17,"Right-drag to orbit   /   Scroll to zoom",12,muted);
    if(ui.devSpecs && ui.panel==Panel::None) {
        const auto debug=g.developerStatus("state");
        rect({room.x+11,room.y+51,room.w-22,68},ink(0x172621,.93f));
        float y=room.y+70;
        for(const auto& row:debug) {label(room.x+20,y,row,12,pale,1);y+=16;}
    }
    if(ui.panel==Panel::GalleryPack) {galleryInventory(g,ui,room);return;}
    if(ui.panel==Panel::Storage) {storagePanel(g,ui,room);return;}
    if(ui.panel!=Panel::None || showEnding) {
        const auto now=std::chrono::steady_clock::now();
        if(seenPanel_!=ui.panel) {seenPanel_=ui.panel;panelAt_=now;}
        const auto v=frame.ui.size(),c=controls_.size();
        panel(g,ui,room,showEnding);
        if(g.operations() && !ui.reduced && !showEnding) {
            const float p=smooth(std::chrono::duration<float>(now-panelAt_).count()/.22f);
            const float dy=(1-p)*9.f;
            for(auto i=v;i<frame.ui.size();++i) {frame.ui[i].y+=dy*scale_;frame.ui[i].ink.a*=mix(.50f,1.f,p);}
            for(auto i=c;i<controls_.size();++i) controls_[i].box.y+=dy;
        }
    } else seenPanel_=Panel::None;
    if(ui.panel==Panel::None && g.prisonMap().eliFeed.lost() &&
       (ended ? endingTime<4.3f : g.tick()-g.prisonMap().eliFeed.start<130))
        galleryTelevision(g,ui,{room.x+room.w-251,room.y+51,236,114});
    else if(modern && ui.panel==Panel::None && g.prisonMap().room>=0 && g.tick()<g.prisonMap().eliFeed.until)
        galleryTelevision(g,ui,{room.x+room.w-251,room.y+51,236,114});
}
void Interface::sceneMarkers(Frame& frame,const Game& game,const Screen& ui,float cursorX,float cursorY,float time) {
    if(game.operations() && !ui.legacyControls) {
        if(game.phase()!=Phase::Playing || game.prisonMap().outside || ui.panel!=Panel::None || game.theft().item>=0 || game.encounters().duel>=0 || game.escapeRoute()>=0)
            dismissWorldMenu(time);
        else sceneMenus(frame,game,ui,time);
        return;
    }
    if(!game.operations() || game.phase()!=Phase::Playing || ui.panel!=Panel::None || game.theft().item>=0) {
        hoverPin_=-1;hoverFade_=0;
        return;
    }
    const auto project=[&](Vec p,Vec& q) {
        const auto& m=frame.light.camera;
        const auto row=[&](int i){return m.at(i,0)*p.x+m.at(i,1)*p.y+m.at(i,2)*p.z+m.at(i,3);};
        const float w=row(3);
        if(w<=.001f) return false;
        const float nx=row(0)/w,ny=row(1)/w,z=row(2)/w;
        if(nx<-.94f || nx>.94f || ny<-.82f || ny>.88f || z<0.f || z>1.f) return false;
        q={(frame.viewport.x+(.5f+.5f*nx)*frame.viewport.w)/scale_,
           (frame.viewport.y+(.5f+.5f*ny)*frame.viewport.h)/scale_,z};
        return true;
    };
    const Vec mouse{cursorX/scale_,cursorY/scale_,0};
    const Frame::Interaction* chosen=nullptr;
    Vec chosenPos{};
    float nearest=16.f;
    for(const auto& pin:frame.interactions) {
        if(pin.kind>int(Hotspot::Person)) continue;
        Vec at;
        if(!project(pin.anchor,at)) continue;
        const float distance=std::hypot(at.x-mouse.x,at.y-mouse.y);
        point(at.x,at.y,6.7f,ink(0x19232b,.43f));
        point(at.x,at.y,3.9f,ink(0xffffff,.74f));
        if(distance<nearest) {nearest=distance;chosen=&pin;chosenPos=at;}
        bind({at.x-9,at.y-9,18,18},Command::WorldObject,pin.kind*128+pin.item);
    }
    if(!chosen) {hoverPin_=-1;hoverFade_=0;return;}
    const int key=chosen->kind*128+chosen->item;
    if(key!=hoverPin_) {hoverPin_=key;hoverAt_=time;}
    hoverFade_=ui.reduced ? 1.f : smooth((time-hoverAt_)/.17f);
    if(hoverFade_<=0.f) return;
    const float right=(frame.viewport.x+frame.viewport.w)/scale_-17;
    const float left=right-std::clamp(measure(chosen->label,12,1)+24,110.f,289.f);
    const float y=std::clamp(chosenPos.y-25.f,frame.viewport.y/scale_+47.f,
        (frame.viewport.y+frame.viewport.h)/scale_-39.f);
    const Vec stop{chosenPos.x<left ? left : right,y+14,0};
    const Vec origin{chosenPos.x,chosenPos.y,0};
    const Vec end=lerp(origin,stop,hoverFade_);
    const Vec d=unit(end-origin),p{-d.y*.65f,d.x*.65f,0};
    polygon({{origin.x+p.x,origin.y+p.y},{end.x+p.x,end.y+p.y},{end.x-p.x,end.y-p.y},{origin.x-p.x,origin.y-p.y}},
            ink(0xffffff,.85f*hoverFade_));
    rect({left,y,right-left,27},ink(0x292c38,.92f*hoverFade_));
    label(left+10,y+18,chosen->label,12,ink(0xffffff,hoverFade_),1);
}
Control Interface::hit(float x,float y) const {
    for(auto it=controls_.rbegin();it!=controls_.rend();++it)
        if(it->box.contains(x/scale_,y/scale_)) return *it;
    return {};
}
}
