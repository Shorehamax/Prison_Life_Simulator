#include "sim.hpp"
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>

namespace wd {
using N=Need;
using A=Action;
using G=Group;
constexpr int width=static_cast<int>(N::Count);
constexpr Vec bowlRest{1.43f,.985f,.313f};
const std::array<const char*,width> needLabels={
    "Food","Hydration","Sleep","Washing","Movement","Companionship","Autonomy","Quiet",
    "Novelty","Tidiness","Contact with family","Privacy","Warmth","Ventilation","Toileting","Oral hygiene",
    "Clean clothing","Light","Orientation to time","Purpose","Eye rest","Posture","Dry bedding","Emotional expression","Stamina","Bowel comfort","Hair care","Nail care","Shoe comfort","Concentration","Confidence","Hand dexterity","Fresh surroundings","Learning","Skin comfort","Daily routine"
};
const std::array<ActionInfo,static_cast<int>(A::Count)> actions={{
    {"meal","Eat a Meal",G::Food,170,N::Food},{"soup","Drink Soup",G::Food,146,N::Food},
    {"water","Drink Water",G::Food,144,N::Hydration},{"tea","Drink Tea",G::Food,144,N::Warmth},
    {"sleep","Sleep",G::Body,325,N::Sleep},{"toilet","Use the Toilet",G::Body,168,N::Toileting},
    {"wash","Wash Face",G::Body,130,N::Washing},{"brush","Brush Teeth",G::Body,142,N::Oral},
    {"clothes","Change Clothes",G::Body,145,N::Clothing},{"blanket","Cover with a Blanket",G::Body,100,N::Warmth},
    {"cushion","Adjust Cushion",G::Body,90,N::Posture},{"bedding","Air Bedding",G::Body,143,N::Bedding},
    {"open_window","Open Window",G::Room,63,N::Ventilation},{"close_window","Close Window",G::Room,63,N::Warmth},
    {"radio_on","Turn Radio On",G::Room,56,N::Novelty},{"radio_off","Turn Radio Off",G::Room,56,N::Quiet},
    {"lamp_on","Turn Reading Lamp On",G::Room,55,N::Light},{"lamp_off","Turn Reading Lamp Off",G::Room,55,N::Eyes},
    {"quilt","Fold Quilt",G::Room,106,N::Tidiness},{"organize","Organize Belongings",G::Room,112,N::Tidiness},
    {"walk","Walk",G::Activity,260,N::Movement},{"stretch","Stretch",G::Activity,121,N::Posture},
    {"read","Read a Book",G::Activity,215,N::Novelty},{"family","Read a Family Letter",G::Activity,184,N::Family},
    {"letter","Write a Letter",G::Activity,207,N::Family},{"clock","Check the Clock",G::Activity,69,N::Time},
    {"eyes","Rest Eyes",G::Activity,156,N::Eyes},{"diary","Write in Diary",G::Activity,178,N::Expression},
    {"talk","Talk",G::Social,147,N::Companionship},{"alone","Spend Time Alone",G::Social,160,N::Privacy},
    {"choose","Choose a Book",G::Social,104,N::Autonomy},{"medical","Call Medical Staff",G::Social,0,N::Companionship},
    {"nap","Take a Nap",G::Body,20*20,N::Sleep},
    {"shower","Take a Shower",G::Body,12*20,N::Washing},
    {"hands","Wash Hands",G::Body,2*20,N::Skin},
    {"floss","Floss Teeth",G::Body,3*20,N::Oral},
    {"comb","Comb Hair",G::Body,4*20,N::Grooming},
    {"nail_care","File Nails",G::Body,12*20,N::Nails},
    {"socks","Change Socks",G::Body,3*20,N::Footwear},
    {"laundry","Wash Laundry",G::Room,40*20,N::Clothing},
    {"sweep","Sweep Floor",G::Room,12*20,N::Tidiness},
    {"basin","Clean Basin",G::Room,8*20,N::Washing},
    {"shoes","Clean Shoes",G::Room,16*20,N::Footwear},
    {"plan","Plan the Day",G::Activity,8*20,N::Rhythm},
    {"breathe","Breathe Slowly",G::Activity,6*20,N::Focus},
    {"exercise","Do Calisthenics",G::Activity,25*20,N::Movement},
    {"daylight","Sit by the Window",G::Activity,18*20,N::Outdoors},
    {"draw","Sketch a Postcard",G::Activity,30*20,N::Dexterity},
    {"puzzle","Solve a Word Puzzle",G::Activity,22*20,N::Focus},
    {"study","Study a Chapter",G::Activity,40*20,N::Learning},
    {"music","Practice Harmonica",G::Activity,15*20,N::Expression},
    {"photo","Look at a Photograph",G::Social,7*20,N::Family},
    {"mend","Mend a Seam",G::Activity,24*20,N::Dexterity},
    {"reflect","Name a Small Success",G::Social,10*20,N::Confidence},
    {"call_home","Call Home",G::Social,12*20,N::Family},
    {"skin_care","Use Hand Balm",G::Body,3*20,N::Skin},
    {"fruit","Eat an Apple",G::Food,8*20,N::Food},
    {"oats","Prepare Extra Oats",G::Food,15*20,N::Food},
    {"rest_legs","Rest After Exertion",G::Body,20*20,N::Stamina},
    {"bind","Bind Library Books",G::Work,90*20,N::Purpose},
    {"sort","Sort the Laundry",G::Work,75*20,N::Purpose},
    {"grow","Tend the Greenhouse",G::Work,105*20,N::Purpose},
    {"print","Print Stationery",G::Work,80*20,N::Purpose},
    {"wipe_desk","Wipe the Desk",G::Room,6*20,N::Tidiness},
    {"clean_mirror","Clean the Mirror",G::Room,5*20,N::Tidiness},
    {"rinse_cup","Rinse the Cup",G::Room,2*20,N::Washing},
    {"scrub_floor","Scrub the Floor",G::Room,18*20,N::Tidiness},
    {"hang_towel","Hang the Towel",G::Room,3*20,N::Bedding},
    {"turn_mattress","Turn the Mattress",G::Room,9*20,N::Bedding},
    {"sort_drawer","Sort the Desk Drawer",G::Room,14*20,N::Autonomy},
    {"count_supplies","Count Supplies",G::Room,8*20,N::Time},
    {"warm_hands","Warm Your Hands",G::Body,6*20,N::Warmth},
    {"cool_face","Cool Your Face",G::Body,4*20,N::Skin},
    {"foot_soak","Soak Your Feet",G::Body,12*20,N::Footwear},
    {"hand_stretch","Stretch Hands",G::Body,5*20,N::Dexterity},
    {"balance","Practise Balance",G::Body,10*20,N::Posture},
    {"wall_push","Do Wall Push-ups",G::Body,14*20,N::Stamina},
    {"ear_rest","Rest in Silence",G::Body,15*20,N::Quiet},
    {"lie_awake","Lie Down Awake",G::Body,14*20,N::Posture},
    {"watch_clouds","Watch the Sky",G::Activity,12*20,N::Outdoors},
    {"read_aloud","Read Aloud",G::Activity,20*20,N::Expression},
    {"origami","Fold a Paper Bird",G::Activity,17*20,N::Dexterity},
    {"shadow_shapes","Make Shadow Shapes",G::Activity,8*20,N::Novelty},
    {"recall_song","Hum a Song",G::Activity,9*20,N::Expression},
    {"make_calendar","Draw a Calendar",G::Activity,16*20,N::Rhythm},
    {"memory_game","Play a Memory Game",G::Activity,13*20,N::Focus},
    {"copy_poem","Copy a Poem",G::Activity,18*20,N::Learning},
    {"story_draft","Draft a Story",G::Activity,28*20,N::Purpose},
    {"practice_letter","Rehearse a Message",G::Social,10*20,N::Confidence},
    {"family_list","Write Down Family Memories",G::Social,21*20,N::Family},
    {"personal_check","Name How You Feel",G::Social,7*20,N::Expression},
    {"chat_door","Talk at the Door",G::Social,10*20,N::Companionship},
    {"slow_sip","Sip a Little Water",G::Food,2*20,N::Hydration},
    {"kitchen","Portion Kitchen Trays",G::Work,70*20,N::Purpose},
    {"tailor","Repair Issue Clothing",G::Work,85*20,N::Purpose},
    {"dispatch","Sort Internal Mail",G::Work,65*20,N::Purpose},
    {"stockroom","Audit the Stockroom",G::Work,95*20,N::Purpose},
    {"repair","Check Workshop Lamps",G::Work,90*20,N::Purpose},
    {"yard_work","Sort Grounds Materials",G::Work,80*20,N::Purpose},
    {"blanket_off","Fold back the blanket",G::Room,20,N::Warmth},
    {"curtain_on","Close the privacy curtain",G::Room,20,N::Privacy},
    {"curtain_off","Open the privacy curtain",G::Room,20,N::Privacy},
    {"fan_on","Start the fan",G::Room,20,N::Ventilation},
    {"fan_off","Stop the fan",G::Room,20,N::Ventilation},
    {"heater_on","Turn on the heater",G::Room,20,N::Warmth},
    {"heater_off","Turn off the heater",G::Room,20,N::Warmth},
    {"ceiling_on","Turn on the ceiling light",G::Room,20,N::Light},
    {"ceiling_off","Turn off the ceiling light",G::Room,20,N::Light},
    {"archive","Restore Archive Records",G::Work,100*20,N::Purpose},
    {"lab","Check Greenhouse Samples",G::Work,100*20,N::Learning},
    {"canteen_job","Run the Canteen Ledger",G::Work,115*20,N::Focus},
    {"electronics","Test Audio Equipment",G::Work,120*20,N::Dexterity},
    {"upholstery","Refurbish Seating",G::Work,130*20,N::Purpose},
    {"quality","Certify Workshop Orders",G::Work,145*20,N::Confidence},
    {"records","Put On a Record",G::Activity,20*20,N::Novelty},
    {"chess","Play a Chess Problem",G::Activity,22*20,N::Focus},
    {"plant","Tend the Potted Plant",G::Room,8*20,N::Purpose},
    {"television","Watch Television",G::Activity,28*20,N::Novelty},
    {"coffee","Make Coffee",G::Food,8*20,N::Warmth},
    {"craft","Build a Model",G::Activity,32*20,N::Dexterity},
    {"magazines","Browse Magazines",G::Activity,14*20,N::Novelty},
    {"tape","Listen to a Tape",G::Activity,19*20,N::Quiet},
    {"waste","Collect Cell Rubbish",G::Work,67*20,N::Movement}
}};
const ActionInfo& info(Action a) { return actions.at(static_cast<std::size_t>(a)); }
bool drinkAction(Action a) { return a==A::Water || a==A::Tea || a==A::Soup || a==A::SlowSip; }

namespace {
constexpr std::array<std::string_view,6> toneNames={"ordinary","cheerful","elated","discouraged","distressed","desperate"};
constexpr std::array<std::string_view,width> needIds={
    "food","hydration","sleep","washing","movement","companionship","autonomy","quiet","novelty","tidiness",
    "family","privacy","warmth","ventilation","toileting","oral","clothing","light","time","purpose","eyes","posture",
    "bedding","expression","stamina","bowels","grooming","nails","footwear","focus","confidence","dexterity","outdoors","learning","skin","rhythm"
};
constexpr std::array<std::string_view,9> conditions={"any","receptive","satisfied","worried","recovering","busy","arrival","assessment","treatment"};
constexpr std::array<std::string_view,8> fragments={"approach","bedside","after_assess","after_aid","absent","alone","resting","discharge"};
bool validId(std::string_view id) {
    return !id.empty() && std::all_of(id.begin(),id.end(),[](char c){return (c>='a' && c<='z') || (c>='0' && c<='9') || c=='_';});
}
bool contains(auto&& values,std::string_view item) { return std::find(values.begin(),values.end(),item)!=values.end(); }
std::vector<std::string> fields(const std::string& raw) {
    std::vector<std::string> result;
    std::istringstream stream(raw);
    for(std::string field;std::getline(stream,field,'|');) result.push_back(field);
    return result;
}
Tick dayLimit(int days) { return days*stepsPerDay; }
bool validDays(int days) { return days>=1 && days<=9999; }
constexpr int index(N n) { return static_cast<int>(n); }
std::string replaceAid(std::string s,const std::string& what) {
    const auto start=s.find("{aid}");
    if(start!=std::string::npos) s.replace(start,5,what);
    return s;
}
const char* stageWords(Stage stage) {
    switch(stage) {
        case Stage::Approaching: return "before medical staff arrived";
        case Stage::Assessment: return "while the assessment was in progress";
        case Stage::Treatment: return "after assessment and before planned care was completed";
        case Stage::Leaving: return "after bedside care was completed";
        default: return "away from medical staff";
    }
}

std::string_view promptId(std::size_t i) { return needIds.at(i); }
Vec thirstyHand(Visual v,float t) {
    const Vec handHome=v.resident+yaw({.28f,1.02f,.12f},v.facing);
    const Vec grip=v.soupVisible ? v.bowl+pitch({-.101f,.014f,0},v.soupTip) :
        v.cup+pitch(Vec{v.cupScale<1 ? .104f : -.104f,.005f,0}*v.cupScale,v.cupTip);
    return lerp(handHome,grip,t);
}
}

std::string_view needKey(unsigned n) { return needIds.at(n); }
Writing::Writing(const std::filesystem::path& path) {
    loadTables(path.parent_path());
    std::ifstream file(path);
    if(!file) throw std::runtime_error("Could not open dialogue data.");
    std::set<std::string> ids, distinct;
    for(std::string raw;std::getline(file,raw);) {
        if(!raw.empty() && raw.back()=='\r') raw.pop_back();
        if(raw.empty() || raw.front()=='#') continue;
        auto f=fields(raw);
        if(f.size()!=6 || !validId(f[0]) || !ids.insert(f[0]).second || f[5].empty() ||
           !distinct.insert(f[5]).second || !contains(conditions,f[3]))
            throw std::runtime_error("Invalid or repeated dialogue row: "+raw);
        auto tag=std::find(toneNames.begin(),toneNames.end(),f[4]);
        if(tag==toneNames.end()) throw std::runtime_error("Unknown tone in "+f[0]);
        const bool action=std::any_of(actions.begin(),actions.end(),[&](const ActionInfo& a){return a.id==f[2];});
        const bool subjectValid=((f[1]=="offer" || f[1]=="offer_expanded") && (action || f[2]=="any")) ||
            (f[1]=="reaction" && validId(f[2])) ||
            (f[1]=="prompt" && (contains(needIds,f[2]) || f[2]=="any")) ||
            (f[1]=="scene" && contains(std::array<std::string_view,16>{"begin","release","illness","recovery","death","death_order","deadline_hour","deadline_quarter","escaped_order","cannot_sleep","work_emergency","work_stopped","awake_end","shift_depart","shift_arrive","shift_home"},f[2])) ||
            (f[1]=="staff" && contains(std::array<std::string_view,3>{"arrival","assessment","treatment"},f[2])) ||
            (f[1]=="report" && contains(fragments,f[2]));
        std::string remainder=f[5];
        if(f[1]=="report" && f[2]=="after_aid") {
            const auto token=remainder.find("{aid}");
            if(token==std::string::npos) throw std::runtime_error("Treatment text needs an aid placeholder: "+f[0]);
            remainder.erase(token,5);
        }
        if(!subjectValid || remainder.find_first_of("{}")!=std::string::npos)
            throw std::runtime_error("Unknown subject or placeholder in "+f[0]);
        lines_.push_back({f[0],f[1],f[2],f[3],static_cast<Tone>(tag-toneNames.begin()),f[5]});
    }
    const auto require=[&](std::string_view channel,std::string_view subject,std::string_view condition) {
        if(std::none_of(lines_.begin(),lines_.end(),[&](const Line& l){
            return l.channel==channel && l.subject==subject && l.condition==condition;
        })) throw std::runtime_error("Missing dialogue pool: "+std::string(channel)+"/"+std::string(subject)+"/"+std::string(condition));
    };
    for(int i=0;i<int(A::Archive);++i) require("offer",actions[i].id,"receptive");
    for(auto c:{"satisfied","worried","recovering","busy"}) require("offer","any",c);
    for(auto c:{"receptive","satisfied","worried","recovering"}) require("offer","soup",c);
    for(auto id:needIds) require("prompt",id,"any");
    for(auto id:{"begin","release","illness","recovery","death","death_order","deadline_hour","deadline_quarter","escaped_order","cannot_sleep","work_emergency","work_stopped","awake_end","shift_depart","shift_arrive","shift_home"}) require("scene",id,"any");
    for(auto id:{"arrival","assessment","treatment"}) require("staff",id,"any");
    for(auto id:fragments) require("report",id,"any");
    for(int i=0;i<6;++i) if(std::none_of(lines_.begin(),lines_.end(),[&](const Line& line){
        return line.channel!="report" && static_cast<int>(line.tone)==i;
    })) throw std::runtime_error("Missing mood in authored dialogue.");
}

Game::Game(std::shared_ptr<const Writing> writing,unsigned seed,int days)
    : Game(std::move(writing),seed,days,false,true,true,true,0) {}
Game::Game(std::shared_ptr<const Writing> writing,unsigned seed,int days,bool classic,bool expanded,bool choreography,bool progressive,int initialLevel,bool renovations,bool balanced,bool enterprise,bool communal,bool community,bool operations,bool dailyFormLimits)
    : classic_(classic),expanded_(expanded && !classic),choreography_(choreography && expanded && !classic),progressive_(progressive && choreography_),renovations_(renovations && progressive_),balanced_(balanced && renovations_),enterprise_(enterprise && balanced_),communal_(communal && enterprise_),community_(community && communal_),operations_(operations && community_),dailyFormLimits_(operations && dailyFormLimits),
      initialLevel_(std::clamp(initialLevel,0,4)),progressLevel_(renovations_ ? 0 : initialLevel_),initialDays_(days),writing_(std::move(writing)),seed_(seed),rng_(seed ? seed : 0xb68ba4b1u),days_(days),physics_(roomPhysics(choreography_)) {
    if(!writing_ || !validDays(days)) throw std::invalid_argument("Enter a sentence from 1 to 9999 days.");
    needs_.fill(7650);
    lastPrompt_.fill(-2500);
    if(progressive_) for(unsigned i=0;i<supplies_.size();++i) supplies_[i]=supplies[i].admission;
    needs_[index(N::Food)]=6320; needs_[index(N::Hydration)]=4730;
    needs_[index(N::Sleep)]=7000; needs_[index(N::Time)]=5850;
    needs_[index(N::Family)]=5780; needs_[index(N::Purpose)]=6440;
    if(!classic_) {
        auto& cup=physics_.bodies.front();
        cup.half=cup.half*.61f;
        cup.center.y=cupRest.y-.115f+cup.half.y;
    }
    nextEpisode_=(315+random(classic_ ? 630 : 4800))*minuteSteps();
    updateVisual(); previous_=view_;
}
unsigned Game::random(unsigned bound) {
    rng_^=rng_<<13; rng_^=rng_>>17; rng_^=rng_<<5;
    return rng_%bound;
}
void Game::log(Kind kind,Request request,int detail) {
    int actor=-1;
    if(community_) switch(kind) {
        case Kind::Social: actor=detail%32;break;
        case Kind::SocialIncident: case Kind::SocialReport: case Kind::HeardInformation:
        case Kind::SharedInformation: case Kind::SocialConfrontation: actor=detail%64;break;
        case Kind::PersonalExchange: case Kind::MeetPrivately: case Kind::RivalTookItem: actor=detail;break;
        default: break;
    }
    events_.push_back({tick_,kind,request.action,request.id,detail,actor>=0 ? personName(actor) : "",kind==Kind::HeardInformation ? contactLine_ : ""});
    if(request.action==A::Medical) recordMedicalEvent(kind,request,detail);
    if(shopping() && (kind==Kind::Purchase || kind==Kind::TradeItem || kind==Kind::CellImproved ||
        kind==Kind::SupplyBought || kind==Kind::Quota || kind==Kind::Permit)) tradedAt_=tick_;
}
void Game::setDeathSentence(bool enabled) {
    if(phase_!=Phase::Ready || (enabled && classic_)) throw std::logic_error("Choose the sentence type at admission.");
    deathSentence_=enabled;initialDeathSentence_=enabled;
}
std::string Game::deadlineCountdown() const {
    const Tick mins=std::max<Tick>(0,(sentenceSteps()-tick_+minuteSteps()-1)/minuteSteps());
    std::ostringstream out;
    if(mins>=1440) out<<mins/1440<<"d ";
    out<<(mins/60)%24<<"h "<<mins%60<<"m";return out.str();
}
void Game::begin() {
    if(phase_!=Phase::Ready) return;
    phase_=Phase::Playing;
    log(Kind::Begin);
    if(enterprise_ && !communal_) log(Kind::ShopSchedule,{},0);
    if(communal_) initPrison();
    if(deathSentence_) log(Kind::ExecutionScheduled);
    speak("scene",deathSentence_ ? "death_order" : "begin","any","Eli",true);
}
int Game::need(N n) const { return needs_[index(n)]; }
void Game::relief(N n,int amount) {
    auto& value=needs_[index(n)];
    if(enterprise_ && amount>0 && wants(n)) amount=amount*(100-expectations()*8)/100;
    value=std::clamp(value+amount,0,10000);
}
Tone Game::tone() const {
    if(health_<2100 || illness_>8800) return Tone::Desperate;
    if(health_<4150 || illness_>6300 || shaken_>6300) return Tone::Distressed;
    if(mood_<4180 || shaken_>3550) return Tone::Discouraged;
    if(mood_>8430 && shaken_<1200) return Tone::Elated;
    if(mood_>6520 && shaken_<2650) return Tone::Cheerful;
    return Tone::Ordinary;
}
void Game::speak(std::string_view channel,std::string_view subject,std::string_view condition,
                 std::string_view person,bool important) {
    if(!important && subtitle_.expires>tick_+95) return;
    int best=-1000000;
    std::vector<const Line*> candidates;
    for(const auto& l:writing_->lines()) {
        const bool extra=expanded_ && channel=="offer" && l.channel=="offer_expanded";
        if(!renovations_ && l.id.starts_with("v7_")) continue;
        if((l.channel!=channel && !extra) || (l.subject!=subject && l.subject!="any") || l.condition!=condition) continue;
        const bool seen=std::find(recent_.begin(),recent_.end(),l.id)!=recent_.end();
        const int distance=std::abs(static_cast<int>(l.tone)-static_cast<int>(tone()));
        const auto previous=sceneVoiceUses_.find(l.id);
        const int repetitions=expanded_ && previous!=sceneVoiceUses_.end() ? int(std::min(previous->second,10000u)) : 0;
        const int score=(l.subject==subject ? (expanded_ ? 500000 : 38) : 0) - (expanded_ ?
            repetitions*32+distance*4+(seen ? 12 : 0) : distance*4+(seen ? 25 : 0));
        if(score>best) { best=score; candidates.clear(); }
        if(score==best) candidates.push_back(&l);
    }
    if(candidates.empty()) return;
    const auto& line=*candidates[random(static_cast<unsigned>(candidates.size()))];
    subtitle_={line.id,std::string(person),line.words,tick_+std::max<Tick>(108,46+line.words.size()*2)};
    if(expanded_) ++sceneVoiceUses_[line.id];
    remember(line.id);
}
void Game::remember(const std::string& id) {
    std::erase(recent_,id);
    recent_.push_back(id);
    if(recent_.size()>16) recent_.erase(recent_.begin());
}
const Line& Game::fragment(std::string_view subject,unsigned salt) const {
    std::vector<const Line*> pool;
    for(const auto& l:writing_->lines()) if(l.channel=="report" && l.subject==subject && l.condition=="any")
        pool.push_back(&l);
    if(pool.empty()) throw std::logic_error("Missing report fragment.");
    const auto pick=(seed_^static_cast<unsigned>(tick_)*0x9e3779b9u^salt*0x85ebca6bu)%pool.size();
    return *pool[pick];
}

void Game::request(A a) { request(a,true); }
void Game::request(A a,bool record) {
    if(phase_!=Phase::Playing || escapeRoute_>=0 || static_cast<unsigned>(a)>=static_cast<unsigned>(A::Count)) return;
    if(enterprise_ && (marketStage_!=MarketStage::Away || theft_.item>=0)) return;
    if(communal_ && (prison_.place!=PublicPlace::Cell || isJob(a))) return;
    if(operations_ && exitSceneProgress()<1.f) return;
    if(operations_ && a==A::Clothes && !task_.request.id) {
        int best=-1;
        for(int id=0;id<6;++id) if(id!=wornGarment(0) && garment(id).state==GarmentState::InLocker &&
            (best<0 || garment(id).soil<garment(best).soil)) best=id;
        if(best>=0) homeAction(HomeAction::Wear,best,record);
        return;
    }
    if(record) input_.push_back({tick_,a});
    Request r{a,++serial_};
    log(Kind::Requested,r);
    if(a==A::Medical) {
        if(visit_.stage!=Stage::Idle) {
            log(Kind::Deferred,r,1);
            log(Kind::Declined,r,1);
            return;
        }
        visit_={Stage::Approaching,0,r,Aid::None,0};
        if(expanded_ && shift_.job!=A::Count) {
            if(!atWork()) {
                if(shift_.stage==ShiftStage::Departing) cutTask();
            }
            else {
                visit_.worksite=shift_.job;
                if(task_.request.id) cutTask();
                shift_.stage=ShiftStage::Working;
                shift_.waitingForDoctor=true;
            }
        }
        log(Kind::Accepted,r);
        log(Kind::Called,r,visit_.worksite==A::Count ? 0 : int(visit_.worksite)+1);
        if(visit_.worksite==A::Count) speak("offer","medical","receptive","Eli",true);
        else speak("scene","work_emergency","any","Eli",true);
        return;
    }
    if(renovations_ && !activityAccess(a).empty()) {
        evaluate(r,false);
        return;
    }
    if(expanded_ && (shift_.job!=A::Count || (isJob(a) && visit_.stage!=Stage::Idle))) {
        log(Kind::Declined,r,5); speak("offer","any","busy","Eli",true); return;
    }
    if(task_.request.id || visit_.stage==Stage::Assessment || visit_.stage==Stage::Treatment) {
        if(pending_) log(Kind::Interrupted,*pending_,1);
        pending_=r; pendingReady_=tick_; log(Kind::Deferred,r);
        speak("offer","any","busy","Eli",true);
        return;
    }
    evaluate(r,false);
}
void Game::evaluate(Request r,bool mayDefer) {
    const auto a=r.action;
    const auto id=info(a).id;
    const auto primary=info(a).primary;
    if(!unavailable(a).empty()) {
        log(Kind::Declined,r,4); subtitle_={"","Eli",unavailable(a),tick_+160}; return;
    }
    const bool repeated=(a==A::WindowOpen && window_) || (a==A::WindowClose && !window_) ||
        (a==A::LampOn && lamp_) || (a==A::LampOff && !lamp_) ||
        (a==A::RadioOn && radio_) || (a==A::RadioOff && !radio_);
    const bool full=expanded_ && (
        ((a==A::Meal || a==A::Fruit || a==A::Oats) && need(N::Food)>=8850) ||
        ((a==A::Water || a==A::Tea || a==A::SlowSip) && need(N::Hydration)>=9300));
    const bool optional=(info(a).group==G::Activity && !(expanded_ && a==A::Walk)) || a==A::Talk || a==A::Choose || a==A::Wash || a==A::Clothes;
    if(full || repeated || ((!expanded_ || a==A::Soup) && drinkAction(a) && (a==A::Soup ? need(N::Food)>8510 && need(N::Hydration)>6500 : need(primary)>9300)) ||
       (!expanded_ && a==A::Meal && need(N::Food)>9110)) {
        log(Kind::Declined,r,repeated ? 3 : 0);
        speak("offer",id,"satisfied","Eli",true);
        return;
    }
    if(optional && (need(N::Privacy)<2100 || need(N::Autonomy)<1450 || (health_<3100 && a==A::Walk))) {
        if(mayDefer || mood_<4150) {
            log(Kind::Declined,r,2);
            speak("offer",id,"worried","Eli",true);
            return;
        }
    }
    if(a==A::Soup && shaken_>4250 && need(N::Expression)<4500) {
        speak("offer",id,"worried","Eli",true);
        if(mayDefer) log(Kind::Declined,r,2);
        else {
            if(pending_) log(Kind::Interrupted,*pending_,1);
            pending_=r; pendingReady_=tick_+150;
            log(Kind::Deferred,r);
        }
        return;
    }
    accept(r);
    if(expanded_ && isJob(a)) {
        speak("scene","shift_depart","any","Eli",true);
        return;
    }
    if(expanded_ && awakeRest_) {
        speak("scene","cannot_sleep","any","Eli",true);
        return;
    }
    const std::string_view condition=(shaken_>900 && illness_<4100 && (drinkAction(a)||a==A::Meal)) ? "recovering" :
        "receptive";
    speak("offer",id,condition,"Eli",true);
}
void Game::accept(Request r) {
    task_={r,0,{},0,physics_.bodies[0].center};
    awakeRest_=likelyAwake(r.action);
    if(expanded_ && isJob(r.action)) log(Kind::Accepted,r);
    Vec target=r.action==A::Soup ? Vec{.69f,0,.28f} : residentHome;
    if(r.action==A::Sleep || r.action==A::Blanket || r.action==A::Cushion || r.action==A::Bedding) target=bedside;
    if(r.action==A::Wash || r.action==A::Brush || r.action==A::Toilet || r.action==A::Clothes)
        target={-2.05f,0,1.64f};
    if(r.action==A::Read || r.action==A::Family || r.action==A::Letter || r.action==A::Diary || r.action==A::Choose)
        target={1.34f,0,-1.22f};
    if(r.action==A::Nap || r.action==A::RestLegs) target=bedside;
    if(!classic_) {
        switch(r.action) {
            case A::Toilet: target={-2.45f,0,1.78f}; break;
            case A::Shower: case A::Hands: case A::Basin: case A::Floss: case A::Comb: target={-2.35f,0,1.30f}; break;
            case A::Daylight: target={-1.05f,0,-1.56f}; break;
            case A::Plan: case A::Puzzle: case A::Draw: case A::Study: case A::Mend: target={1.36f,0,-1.18f}; break;
            default: break;
        }
    }
    if(expanded_) {
        switch(r.action) {
            case A::LieAwake: case A::TurnMattress: case A::HangTowel: target=bedside; break;
            case A::RinseCup: case A::CleanMirror: case A::FootSoak: case A::CoolFace: target={-2.35f,0,1.30f}; break;
            case A::WatchClouds: case A::ShadowShapes: target={-1.05f,0,-1.56f}; break;
            case A::ChatDoor: target={2.48f,0,-1.33f}; break;
            case A::Origami: case A::CopyPoem: case A::MakeCalendar: case A::WipeDesk: case A::StoryDraft:
            case A::SortDrawer: case A::CountSupplies: target={1.36f,0,-1.18f}; break;
            default: break;
        }
    }
    if(progressive_ && routine(r.action).site!=Site::None) target=location(routine(r.action).site).feet;
    const auto station=stationFor(r.action);
    if(choreography_ && station.fixture!=Fixture::None) {
        target=station.approach;
        if(r.action==A::Clothes) {
            task_.priorOutfit=outfit_;
            task_.plannedOutfit=(outfit_+1)%(inventory_[7] ? 3 : 2);
        }
    }
    if(isJob(r.action)) { target=resident_; startWork(r.action); }
    task_.duration=duration(r.action);
    if(communal_ && r.action==A::Meal) task_.packedFood=prison_.selectedFood;
    task_.route=walkingRoute(resident_,target,choreography_);
    if(r.action==A::Walk) {
        Vec start=target;
        for(Vec end:{Vec{-.95f,0,.93f},Vec{-2.02f,0,1.28f},Vec{-2.90f,0,.73f},
                     Vec{-2.90f,0,-1.35f},Vec{-2.02f,0,1.28f},Vec{.10f,0,1.15f},residentHome}) {
            const auto path=walkingRoute(start,end,choreography_);
            task_.route.insert(task_.route.end(),path.begin(),path.end());
            if(!path.empty()) start=end;
        }
    }
    if(!expanded_ || !isJob(r.action)) log(Kind::Accepted,r);
}
Tick Game::elapsedRest() const {
    if(!progressive_) return task_.elapsed;
    const Tick entry=std::min<Tick>(57,task_.duration*22/100);
    const Tick exit=std::min<Tick>(44,task_.duration*18/100);
    return std::max<Tick>(0,std::min(task_.elapsed,task_.duration-exit)-entry);
}
void Game::logRest() {
    const auto action=task_.request.action;
    if(classic_ || !task_.request.id || (action!=A::Sleep && action!=A::Nap)) return;
    const auto minutes=elapsedRest()/minuteSteps();
    if(minutes>0) log(awakeRest_ ? Kind::AwakeRest : Kind::Rested,task_.request,int(minutes));
}
void Game::cutTask() {
    if(!task_.request.id) return;
    logRest();
    if(service_.explicitShower && task_.request.action==A::Shower) {
        service_.explicitShower=false;service_.showerProduct=0;
    }
    log(Kind::Interrupted,task_.request);
    if(choreography_ && view_.care.fixture!=Fixture::None && task_.elapsed>0) {
        interruptedCare_=view_.care; careInterruptedAt_=tick_;
    }
    if(progressive_ && routine(task_.request.action).site!=Site::None && task_.elapsed>0) {
        interruptedRoutine_=view_.routine; routineInterruptedAt_=tick_;
        log(Kind::RoutinePaused,task_.request,int(task_.elapsed/minuteSteps()));
    }
    if(expanded_ && isJob(task_.request.action)) {
        log(Kind::ShiftStopped,task_.request,visit_.worksite==A::Count ? 0 : 1);
        if(balanced_ && shift_.stage==ShiftStage::Working) settleWork(task_.request);
        if(visit_.worksite!=A::Count) shift_.waitingForDoctor=true;
        else if(shift_.stage==ShiftStage::Departing && !atWork()) {
            const float p=shiftTravel();
            startReturn();
            if(p<.34f) {
                shift_.doorStart=resident_; shift_.path=walkingRoute(resident_,residentHome,choreography_);
                shift_.stageSince=tick_-80;
            } else shift_.stageSince=tick_-Tick((1-p)*shiftTravelSteps);
        }
        else startReturn();
    } else shift_={};
    awakeRest_=false;
    task_={};
    if(heldCup_) {
        physics_.release(0,{.08f,0,0});
        heldCup_=false;
    }
}
void Game::updateTask() {
    if(expanded_ && shift_.job!=A::Count && shift_.stage!=ShiftStage::Working) {
        updateShift();
        return;
    }
    if(!task_.request.id && pending_ && tick_>=pendingReady_ && visit_.stage!=Stage::Assessment && visit_.stage!=Stage::Treatment) {
        const auto r=*pending_; pending_.reset(); evaluate(r,true);
    }
    const auto a=task_.request.action;
    if(!task_.request.id) {
        if(!clearWalk(resident_,resident_,choreography_)) return;
        facing_=angleLerp(facing_,.18f,.06f);
        return;
    }
    if(task_.next<task_.route.size()) {
        const auto goal=task_.route[task_.next];
        const Vec previous=resident_;
        const float cooperation=.62f+static_cast<float>(mood_)*.000046f+
                                static_cast<float>(need(N::Autonomy)+need(N::Privacy))*.000012f;
        resident_=walkStep(resident_,goal,1.25f*cooperation*fixedStep);
        const auto movement=resident_-previous;
        if(length(movement)>.001f) facing_=angleLerp(facing_,std::atan2(movement.x,movement.z),.22f);
        if(length(resident_-goal)<.0001f) ++task_.next;
        stride_+=length(movement)*14.f;
        return;
    }
    const auto station=stationFor(a);
    const auto site=routine(a).site;
    const float direction=progressive_ && site!=Site::None ? location(site).heading : choreography_ && station.fixture!=Fixture::None ? station.facing : (a==A::Wash || a==A::Brush || a==A::Toilet || a==A::Clothes) ? -1.35f :
        ((a==A::Read || a==A::Family || a==A::Letter || a==A::Diary) ? .07f : .18f);
    facing_=angleLerp(facing_,direction,.16f);
    const int slow=classic_ && (info(a).group==G::Activity || info(a).group==G::Body) ?
        (std::max(0,4500-mood_)+std::max(0,4500-need(N::Privacy)))/92 : 0;
    ++task_.elapsed;
    if(choreography_ && station.fixture!=Fixture::None) advanceCare(task_.request);
    if(progressive_) {
        useStationSupply(task_.request);
        if(site!=Site::None && task_.elapsed==1) {
            log(Kind::RoutineArrival,task_.request,int(site));
            careReaction(std::string(info(a).id)+"_start");
        }
    }
    if(task_.elapsed>=task_.duration+slow) {
        const auto r=task_.request;
        logRest();
        task_={};
        if(heldCup_) { physics_.release(0); heldCup_=false; }
        if(awakeRest_) {
            relief(N::Eyes,580); relief(N::Posture,450);
            speak("scene","awake_end","any","Eli",true);
        } else complete(r);
        if(progressive_ && site!=Site::None) {
            if(a==A::Sleep || a==A::Nap) {
                if(!awakeRest_) log(Kind::RoutineDone,r);
            } else log(Kind::RoutineDone,r);
            if(!awakeRest_) careReaction(std::string(info(a).id)+"_done");
            if(awakeRest_) markPractice(a);
        }
        awakeRest_=false;
    }
}
void Game::complete(Request r) {
    switch(r.action) {
        case A::Meal:
            if(!choreography_) {
                if(!classic_) {++freeMeals_;foodTransit_+=2600;}
                relief(N::Food,classic_ ? 4800 : 3450); relief(N::Hydration,360);
            }
            relief(N::Purpose,440);
            break;
        case A::Soup: if(!classic_) { ++freeMeals_; foodTransit_+=1800; fluid_+=1520; } relief(N::Food,balanced_ ? 1680 : 2930); relief(N::Hydration,balanced_ ? 1770 : classic_ ? 2000 : 1210); relief(N::Warmth,2050); break;
        case A::Water: if(!classic_) fluid_+=1780; relief(N::Hydration,classic_ ? 6230 : 1530); if(classic_) relief(N::Toileting,-570); break;
        case A::Tea: if(!classic_) { fluid_+=1480; --inventory_[8]; } relief(N::Hydration,classic_ ? 3700 : 1360); relief(N::Warmth,2900); relief(N::Quiet,620); break;
        case A::Sleep: if(classic_) relief(N::Sleep,7420); relief(N::Eyes,1700); relief(N::Posture,1250); break;
        case A::Toilet:
            if(classic_) relief(N::Toileting,7700);
            else if(!choreography_) applyToiletResult(r);
            relief(N::Privacy,430);
            break;
        case A::Wash: if(!choreography_) {relief(N::Washing,4520); relief(N::Warmth,-390);} break;
        case A::Brush: relief(N::Oral,6200); relief(N::Washing,450); break;
        case A::Clothes:
            if(!choreography_) {
                if(!classic_) applyOutfit(r,(outfit_+1)%(inventory_[7] ? 3 : 2));
                else {relief(N::Clothing,5850); relief(N::Privacy,500);}
            }
            break;
        case A::Blanket: blanket_=true; if(!expanded_) {relief(N::Warmth,4600); relief(N::Quiet,520);} break;
        case A::Cushion: relief(N::Posture,5680); relief(N::Sleep,420); break;
        case A::Bedding: blanket_=false; relief(N::Bedding,6350); relief(N::Ventilation,660); break;
        case A::WindowOpen: window_=true; if(classic_) relief(N::Ventilation,820); break;
        case A::WindowClose: window_=false; if(classic_) relief(N::Quiet,690); break;
        case A::RadioOn: radio_=true; if(classic_) relief(N::Novelty,950); break;
        case A::RadioOff: radio_=false; if(classic_) relief(N::Quiet,850); break;
        case A::LampOn: lamp_=true; if(classic_) relief(N::Light,900); break;
        case A::LampOff: lamp_=false; if(classic_) relief(N::Eyes,750); break;
        case A::Quilt: relief(N::Tidiness,3700); relief(N::Bedding,900); break;
        case A::Organize: relief(N::Tidiness,6450); relief(N::Purpose,700); break;
        case A::Walk: relief(N::Movement,6400); relief(N::Posture,3700); relief(N::Sleep,-470); break;
        case A::Stretch: relief(N::Posture,5000); relief(N::Movement,2700); break;
        case A::Read: relief(N::Novelty,4800); relief(N::Purpose,2500); relief(N::Eyes,-750); break;
        case A::Family: relief(N::Family,5000); relief(N::Expression,1000); break;
        case A::Letter: relief(N::Family,4250); relief(N::Expression,2600); relief(N::Purpose,1600); break;
        case A::Clock: relief(N::Time,7000); relief(N::Autonomy,450); break;
        case A::Eyes: relief(N::Eyes,6650); relief(N::Quiet,900); break;
        case A::Diary: relief(N::Expression,5990); relief(N::Purpose,3400); shaken_=std::max(0,shaken_-380); break;
        case A::Talk: relief(N::Companionship,5700); relief(N::Expression,2500); relief(N::Privacy,-590); break;
        case A::Alone: relief(N::Privacy,6300); relief(N::Autonomy,4100); relief(N::Quiet,2000); break;
        case A::Choose: relief(N::Autonomy,6400); relief(N::Novelty,3300); break;
        case A::Shower:
            if(!service_.explicitShower) relief(N::Washing,7000);
            break;
        case A::Hands: if(!choreography_) relief(N::Skin,1400); break;
        case A::Floss: relief(N::Oral,2800); break;
        case A::Comb: relief(N::Grooming,6500); break;
        case A::NailCare: relief(N::Nails,8200); break;
        case A::Socks: relief(N::Footwear,4300); break;
        case A::Laundry: relief(N::Clothing,6000); break;
        case A::Sweep: relief(N::Tidiness,4200); break;
        case A::Basin: relief(N::Washing,2200); break;
        case A::Shoes: relief(N::Footwear,6500); break;
        case A::Plan: relief(N::Rhythm,6700); break;
        case A::Breathe: relief(N::Focus,4400); break;
        case A::Exercise: relief(N::Movement,5900); break;
        case A::Daylight: relief(N::Outdoors,5100); break;
        case A::Draw: relief(N::Dexterity,5500); break;
        case A::Puzzle: relief(N::Focus,5100); break;
        case A::Study: relief(N::Learning,6400); break;
        case A::Music: relief(N::Expression,5400); break;
        case A::Photo: relief(N::Family,4000); break;
        case A::Mend: relief(N::Dexterity,5900); break;
        case A::Reflect: relief(N::Confidence,5900); break;
        case A::CallHome: relief(N::Family,7100); break;
        case A::RestLegs: relief(N::Stamina,2500); break;
        case A::SkinCare: --inventory_[9]; relief(N::Skin,6600); break;
        case A::Fruit: if(!choreography_) {--inventory_[10]; relief(N::Food,1300); relief(N::Hydration,440); foodTransit_+=800;} break;
        case A::Oats: if(!choreography_) {--inventory_[11]; relief(N::Food,2900); foodTransit_+=1900;} break;
        case A::BlanketOff: blanket_=false; break;
        case A::CurtainOn: case A::CurtainOff: roomSettings_[0]=r.action==A::CurtainOn; break;
        case A::FanOn: case A::FanOff: roomSettings_[1]=r.action==A::FanOn; break;
        case A::HeaterOn: case A::HeaterOff: roomSettings_[2]=r.action==A::HeaterOn; break;
        case A::CeilingOn: case A::CeilingOff: roomSettings_[3]=r.action==A::CeilingOn; break;
        case A::SlowSip: fluid_+=600; relief(N::Hydration,680); break;
        case A::WipeDesk: relief(N::Tidiness,progressive_ ? 1800 : 2600); if(progressive_) relief(N::Focus,900); break;
        case A::CleanMirror: relief(N::Tidiness,progressive_ ? 2200 : 2600); if(progressive_) relief(N::Grooming,850); break;
        case A::ScrubFloor:
            relief(N::Tidiness,progressive_ ? 3950 : 2600);
            if(progressive_) {relief(N::Stamina,-920);relief(N::Hydration,-380);relief(N::Posture,-590);}
            break;
        case A::RinseCup: relief(N::Washing,850); relief(N::Tidiness,550); break;
        case A::HangTowel: relief(N::Bedding,progressive_ ? 1500 : 2500); if(progressive_) relief(N::Ventilation,930); break;
        case A::TurnMattress: relief(N::Bedding,progressive_ ? 3800 : 2500);
            if(progressive_) {relief(N::Posture,2100);relief(N::Stamina,-380);} break;
        case A::SortDrawer: relief(N::Autonomy,2500); relief(N::Tidiness,2100); break;
        case A::CountSupplies: relief(N::Time,2700); relief(N::Rhythm,progressive_ ? 1250 : 2400);
            if(progressive_) relief(N::Autonomy,1150); break;
        case A::MakeCalendar: relief(N::Time,progressive_ ? 4750 : 2700); relief(N::Rhythm,progressive_ ? 3200 : 2400); break;
        case A::WarmHands: relief(N::Warmth,2400); relief(N::Dexterity,1200); break;
        case A::CoolFace: relief(N::Skin,1700); relief(N::Warmth,-400); break;
        case A::FootSoak: relief(N::Footwear,2600); relief(N::Washing,1500); break;
        case A::HandStretch: relief(N::Dexterity,progressive_ ? 3650 : 2800); relief(N::Focus,progressive_ ? 480 : 1250); break;
        case A::Origami: relief(N::Dexterity,progressive_ ? 2330 : 2800); relief(N::Focus,progressive_ ? 1840 : 1250);
            if(progressive_) relief(N::Novelty,1590); break;
        case A::Balance: relief(N::Movement,progressive_ ? 1710 : 3000); relief(N::Posture,progressive_ ? 3850 : 2300);
            relief(N::Stamina,progressive_ ? -210 : -740); if(progressive_) relief(N::Focus,1320); break;
        case A::WallPush: relief(N::Movement,progressive_ ? 4070 : 3000); relief(N::Posture,progressive_ ? 1440 : 2300);
            relief(N::Stamina,progressive_ ? -940 : -740); if(progressive_) relief(N::Hydration,-310); break;
        case A::EarRest: relief(N::Quiet,2900); relief(N::Focus,1300); break;
        case A::LieAwake: relief(N::Posture,2600); relief(N::Eyes,1100); break;
        case A::WatchClouds: relief(N::Outdoors,2800); relief(N::Eyes,2300); break;
        case A::ReadAloud: relief(N::Expression,3000); if(progressive_) relief(N::Learning,1450); break;
        case A::RecallSong: relief(N::Expression,progressive_ ? 1950 : 3000); if(progressive_) relief(N::Novelty,2240); break;
        case A::PersonalCheck: relief(N::Expression,progressive_ ? 2830 : 3000);
            if(progressive_) {relief(N::Confidence,1440);shaken_=std::max(0,shaken_-300);} break;
        case A::ShadowShapes: relief(N::Novelty,2000); relief(N::Dexterity,850); break;
        case A::MemoryGame: relief(N::Focus,2800); relief(N::Confidence,1600); break;
        case A::CopyPoem: relief(N::Learning,2800); relief(N::Expression,1100); break;
        case A::StoryDraft: relief(N::Purpose,3100); relief(N::Expression,1700); break;
        case A::PracticeLetter: relief(N::Confidence,2800); relief(N::Family,950); break;
        case A::FamilyList: relief(N::Family,3000); relief(N::Expression,1200); break;
        case A::ChatDoor: relief(N::Companionship,2900); break;
        case A::Bind: case A::Sort: case A::Grow: case A::Print: case A::Kitchen: case A::Tailor:
        case A::Dispatch: case A::Stockroom: case A::Repair: case A::YardWork: case A::Archive: case A::Lab: case A::Canteen: case A::Electronics: case A::Upholstery: case A::Quality: case A::WasteCollection: payWork(r); break;
        case A::Records: relief(N::Novelty,6200); relief(N::Expression,3300); relief(N::Quiet,-500); break;
        case A::Chess: relief(N::Focus,6100); relief(N::Confidence,3700); relief(N::Learning,2800); break;
        case A::Plant: relief(N::Purpose,4600); relief(N::Outdoors,2400); relief(N::Rhythm,1800); break;
        case A::Television: relief(N::Novelty,6900); relief(N::Companionship,2700); relief(N::Eyes,-680); break;
        case A::Coffee: relief(N::Warmth,2400); relief(N::Hydration,800); relief(N::Focus,2100); relief(N::Sleep,-400); fluid_+=1000; break;
        case A::Craft: relief(N::Dexterity,6100); relief(N::Purpose,4400); relief(N::Expression,3200); break;
        case A::Magazines: relief(N::Novelty,4700); relief(N::Learning,2600); relief(N::Eyes,-470); break;
        case A::Tape: relief(N::Quiet,5900); relief(N::Expression,3100); shaken_=std::max(0,shaken_-950); break;
        default: break;
    }
    if(!classic_ && !(choreography_ && stationFor(r.action).fixture!=Fixture::None) && events_.back().request==r.id) {
        const auto& result=events_.back();
        if(result.kind==Kind::ToiletResult || result.kind==Kind::Rested || result.kind==Kind::Garment || result.kind==Kind::ShiftPay)
            subtitle_={"","Duty desk",eventText(result),tick_+185};
    }
    if(renovations_) {
        if((r.action==A::Sleep || r.action==A::Nap || r.action==A::RestLegs) && installed(CellUpgrade::Mattress)) {
            relief(N::Bedding,1100); relief(N::Posture,700);
        }
        if(r.action==A::Exercise && installed(CellUpgrade::Training)) {
            if(!balanced_) {relief(N::Stamina,-780); relief(N::Hydration,-410);}
            relief(N::Posture,920);
        }
        if(routine(r.action).site==Site::Desk && installed(CellUpgrade::Desk)) relief(N::Eyes,620);
        if(r.action==A::Shower) { relief(N::Skin,1600); relief(N::Warmth,650); }
        if(r.action==A::CallHome) relief(N::Companionship,1750);
    }
    if(operations_) {
        if(r.action==A::Shower && (prison_.place==PublicPlace::Showers || service_.explicitShower)) {
            const int product=service_.showerProduct;
            constexpr std::array cleaning{4300,7150,7750,5100};
            relief(N::Washing,service_.explicitShower ? cleaning[product] : 3400+product*760);
            relief(N::Skin,1200+(product==2 ? 1750 : 0));
            relief(N::Grooming,930+(product==3 ? 4200 : 0));
            service_.showerProduct=0;service_.explicitShower=false;
        }
        if(r.action==A::Tea || r.action==A::Coffee) produceWaste(Waste::Wrapper);
        if(r.action==A::Letter || r.action==A::Craft) produceWaste(Waste::Paper);
        if(r.action==A::Mend) produceWaste(Waste::Cloth);
        if(r.action==A::ScrubFloor && (service_.wetFloor || wasteCount(2))) {
            for(unsigned i=0;i<service_.floor.size();++i) {
                service_.loose[i]+=service_.floor[i];service_.floor[i]=0;
            }
            service_.wetFloor=false;log(Kind::FloorCleaned);
        }
    }
    if(communal_ && r.action==A::Letter && credits_>0) {--credits_;log(Kind::PostedLetter,r,1);}
    if(balanced_) balanceActivity(r.action);
    if(encounters_.used && r.action==A::Exercise) ++encounters_.strength;
    log(Kind::Completed,r,choreography_ && tableMeal(r.action) ? 1 : 0);
    markPractice(r.action);
}
void Game::updateVisit() {
    if(visit_.stage==Stage::Idle) return;
    ++visit_.elapsed;
    const auto clinic=visit_.clinic;
    const bool inClinic=clinic!=ClinicCare::None;
    const Tick treatmentTime=clinic==ClinicCare::Surgery ? minuteSteps()*36 :
        clinic==ClinicCare::Injection ? minuteSteps()*15 : clinic==ClinicCare::Support ? minuteSteps()*18 : 125;
    switch(visit_.stage) {
        case Stage::Approaching:
            if(visit_.elapsed>=(inClinic ? 68 : 180)) {
                visit_.stage=Stage::Assessment; visit_.elapsed=0;
                log(Kind::Arrived,visit_.request,visit_.worksite==A::Count ? 0 : int(visit_.worksite)+1); cutTask();
                speak("staff","arrival","any","Doctor",true);
            }
            break;
        case Stage::Assessment:
            if(visit_.elapsed>=(inClinic ? minuteSteps()*7 : 100)) {
                visit_.stage=clinic==ClinicCare::Exam ? Stage::Leaving : Stage::Treatment; visit_.elapsed=0;
                if(!inClinic || clinic==ClinicCare::Support) planMedicalCare();
                log(Kind::Assessed,visit_.request,static_cast<int>(visit_.aid));
                if(visit_.emergency && health_>6500 && illness_<3400 && shaken_<6500 &&
                    need(N::Hydration)>3200 && need(N::Food)>2400 && need(N::Warmth)>2500 &&
                    need(N::Stamina)>2000 && need(N::Sleep)>1700) {
                    visit_.stage=Stage::Leaving;
                    medicalRecords_.back().unjustified=true;
                    const int fine=std::min(credits_,std::min(8,2*++service_.falseCalls));
                    credits_-=fine;prison_.wallet+=fine;
                    log(Kind::FalseEmergency,visit_.request,fine);
                    subtitle_={"emergency_warning","Doctor","I found no emergency. The duty desk has recorded the call. Ask for a routine examination at the infirmary.",tick_+210};
                    break;
                }
                speak("staff","assessment","any","Doctor",true);
            }
            break;
        case Stage::Treatment:
            if(visit_.elapsed>=treatmentTime) {
                visit_.stage=Stage::Leaving; visit_.elapsed=0;
                const int effect=medicalBenefit();
                visit_.benefit=effect;
                lastVisit_=tick_; ++visitsCompleted_;
                log(Kind::Treated,visit_.request,static_cast<int>(visit_.aid));
                const int oldIllness=illness_;
                illness_=std::max(0,illness_-effect*(clinic==ClinicCare::Surgery ? 3 : clinic==ClinicCare::Injection ? 2 : 1));
                if(oldIllness && !illness_) {
                    log(Kind::Recovered,{},2); severe_=false; immunity_=230;
                } else if(severe_ && oldIllness>=5500 && illness_<5500) {
                    log(Kind::Stabilized,{},2);
                }
                health_=std::min(10000,health_+effect/(clinic==ClinicCare::Surgery ? 1 : inClinic ? 3 : 8));
                applyMedicalAid(visit_.aid,effect);
                if(visit_.secondary!=Aid::None) applyMedicalAid(visit_.secondary,effect/2);
                relief(N::Companionship,effect/2);
                if(hasMedicalReport() && medicalRecords_.back().request==visit_.request.id) {
                    medicalRecords_.back().afterCare=healthReading();
                    medicalRecords_.back().benefit=effect;
                }
                speak("staff","treatment","any","Doctor",true);
            }
            break;
        case Stage::Leaving:
            if(visit_.elapsed>=(inClinic ? 64 : 125)) {
                log(Kind::Departed,visit_.request); log(Kind::Completed,visit_.request);
                if(visit_.worksite!=A::Count) startReturn();
                visit_={};
            }
            break;
        default: break;
    }
}
void Game::updateBody() {
    const int minute=static_cast<int>((480+tick_/minuteSteps())%1440);
    const bool night=minute>1200 || minute<390;
    const bool onMattress=!progressive_ ? task_.elapsed>0 :
        task_.elapsed>std::min<Tick>(57,task_.duration*22/100) && task_.elapsed<task_.duration-std::min<Tick>(44,task_.duration*18/100);
    const bool resting=(task_.request.action==A::Sleep || task_.request.action==A::Nap) && onMattress && !awakeRest_;
    constexpr int rates[width]={8,11,6,4,5,5,3,3,5,4,4,3,3,7,6,4,4,4,5,4,6,5,4,4};
    if(classic_) { for(int i=0;i<24;++i) relief(static_cast<N>(i),-rates[i]); }
    else dailyMetabolism(resting);
    if(classic_ && resting) { relief(N::Sleep,31); relief(N::Eyes,13); relief(N::Posture,9); }
    if(!confined() && (!expanded_ || shift_.job==A::Count)) {
        if(window_) { relief(N::Ventilation,20); relief(N::Warmth,night ? -16 : -6); relief(N::Quiet,-5); }
        else { relief(N::Quiet,6); if(!night) relief(N::Warmth,4); }
        if(blanket_) relief(N::Warmth,night ? 9 : 12);
        if(refinedServices()) updateRoomComfort(resting);
        else if(radio_) { relief(N::Novelty,11); relief(N::Quiet,resting ? -19 : -8); }
        if(lamp_ || !night) relief(N::Light,7);
        if(lamp_ && resting && !refinedServices()) relief(N::Sleep,-13);
        if(!lamp_ && night) relief(N::Eyes,5);
    } else if(!night) relief(N::Light,7);
    if(task_.elapsed && task_.request.action==A::Alone) relief(N::Privacy,28);
    if(task_.elapsed && task_.request.action==A::Talk) relief(N::Privacy,-10);
    if(expanded_ && !confined() && shift_.job==A::Count) {
        if(roomSettings_[0]) { relief(N::Privacy,15); relief(N::Light,-5); }
        if(roomSettings_[1]) { relief(N::Ventilation,13); relief(N::Quiet,-8); relief(N::Warmth,-6); }
        if(roomSettings_[2]) { relief(N::Warmth,19); relief(N::Hydration,-2); }
        if(roomSettings_[3]) { relief(N::Light,13); if(resting && !refinedServices()) relief(N::Sleep,-5); }
    }
    if(immunity_) --immunity_;
    if(tick_>=nextEpisode_) {
        if(!illness_ && !immunity_) {
            ++episode_;
            severe_=random(5)<2;
            illness_=severe_ ? 5830+static_cast<int>(random(1431)) : 1350+static_cast<int>(random(1091));
            shaken_=std::max(shaken_,severe_ ? 5880 : 1300);
            log(severe_ ? Kind::SevereOnset : Kind::MildOnset);
            speak("scene","illness","any","Eli",true);
        }
        nextEpisode_=tick_+(classic_ ? 790+random(1690) : 2880+random(7200))*minuteSteps();
    }
    const int care=(need(N::Hydration)+need(N::Food)+need(N::Sleep)+need(N::Warmth)+need(N::Ventilation))/5;
    if(illness_) {
        const int delta=severe_ ? (care>6850 ? -17 : (care>5010 ? -2 : 18)) : (care>4610 ? -17 : 14);
        const int before=illness_;
        illness_=std::clamp(illness_+delta,0,10000);
        if(!illness_) {
            log(Kind::Recovered,{},1); severe_=false; immunity_=235;
            speak("scene","recovery","any","Eli",true);
        } else if(severe_ && before>=5500 && illness_<5500) {
            log(Kind::Stabilized,{},1);
            speak("scene","recovery","any","Eli",true);
        }
        if(!severe_ && illness_>5490) { severe_=true; log(Kind::SevereOnset,{},1); }
    }
    const auto deficit=[&](N n,int threshold,int scale) { return std::max(0,threshold-need(n))/scale; };
    const int cost=deficit(N::Hydration,3390,88)+deficit(N::Food,2420,126)+deficit(N::Sleep,1770,182)+
        deficit(N::Warmth,1800,156)+std::max(0,illness_-1750)/236;
    // Critical depletion accumulates over sustained hours and days in the modern clock.
    const int critical=int(need(N::Hydration)<3390)+int(need(N::Food)<2420)+
        int(need(N::Sleep)<1770)+int(need(N::Warmth)<1800)+int(illness_>5200);
    const int damage=enterprise_ && critical>=2 ? cost*(2+critical*critical)/9 :
        classic_ ? cost : (cost+int((tick_/minuteSteps())%7))/7;
    if(cost) health_=std::max(0,health_-damage);
    else if(care>5240) health_=std::min(10000,health_+9);
    if(illness_>5350 || health_<3450) shaken_=std::min(10000,shaken_+19);
    else shaken_=std::max(0,shaken_-(care>6000 ? 11 : 4));
    if(expanded_ && health_>0 && isJob(task_.request.action) && shift_.stage==ShiftStage::Working &&
       (need(N::Stamina)<450 || need(N::Toileting)<500 || need(N::Bowels)<350)) {
        cutTask();
        speak("scene","work_stopped","any","Eli",true);
    }
    int comfort=0;
    const int activeNeeds=classic_ ? 24 : width;
    for(int i=0;i<activeNeeds;++i) comfort+=needs_[i];
    const int desired=std::clamp(comfort/activeNeeds+930-illness_/3-shaken_/3-
        (enterprise_ ? expectations()*340+(confined() ? 1850 : 0) : 0),0,10000);
    int drift=std::clamp((desired-mood_)/17,-92,93);
    if(operations_ && drift<0) {
        int comfortFit=0;
        for(int id:service_.worn) if(service_.wardrobe[id].soil<4400) comfortFit+=garments[id].style;
        drift=std::min(-1,drift*(100-2*comfortFit)/100);
    }
    mood_+=drift;

    if(enterprise_) updateWellbeing(critical,care,resting);
    advanceProgression();
    if(tick_>=nextPrompt_) {
        std::size_t main=0;
        int lowest=10500;
        for(int i=0;i<activeNeeds;++i) {
            const bool critical=i==index(N::Hydration)||i==index(N::Food)||i==index(N::Sleep)||i==index(N::Warmth);
            const int criticalPriority=critical && needs_[i]<5200 ? 4400 : (i==index(N::Hydration) ? 1470 : 0);
            const Tick age=tick_-lastPrompt_[i];
            const int repetition=expanded_ ? int(std::max<Tick>(0,3800-age*3)) : int(std::max<Tick>(0,1350-age));
            const int salience=needs_[i]-criticalPriority+repetition;
            if(salience<lowest) { lowest=salience; main=static_cast<std::size_t>(i); }
        }
        if(escapeRoute_<0 && !resting && subtitle_.expires<=tick_+95 && visit_.stage!=Stage::Assessment && visit_.stage!=Stage::Treatment) {
            if(enterprise_ && (crisisWarning() || (mood_<3500 && shaken_>4300)))
                enterpriseSpeech(crisisWarning() ? "crisis" : "low");
            else if(enterprise_ && mood_>7000 && shaken_<1800 && lowest>5200) enterpriseSpeech("happy");
            else if(expanded_ && lowest<7600) {
                giveNeedVoice(static_cast<int>(main));
            } else if(!expanded_ && !classic_ && lowest<6500) contextualNeed(static_cast<int>(main));
            else speak("prompt",lowest<5000 ? promptId(main) : "any","any");
            lastPrompt_[main]=tick_;
        }
        nextPrompt_=tick_+(expanded_ ? 540 : 256)+random(expanded_ ? 305 : 155);
    }
}
void Game::updateVisual() {
    Visual v;
    v.cupScale=classic_ ? 1.f : .61f;
    if(operations_) {v.garments=service_.worn;for(int i=0;i<3;++i) v.garmentSoil[i]=service_.wardrobe[service_.worn[i]].soil;}
    v.outfit=outfit_; v.activity=task_.request.action; v.awakeRest=awakeRest_ || v.activity==A::LieAwake;
    if(expanded_ && shift_.stage==ShiftStage::Working)
        v.gesture=saturate(1.f-float(tick_-shift_.gestureAt)/21.f);
    v.activityPhase=task_.duration ? float(task_.elapsed)/task_.duration : 0;
    v.resident=resident_; v.facing=facing_; v.step=stride_; v.window=hinge_.angle;
    v.weariness=saturate((7300.f-health_)/6900.f+illness_/14800.f+shaken_/32000.f);
    v.bright=saturate((mood_-5360.f)/3800.f);
    v.bend=.13f*v.weariness-.07f*v.bright;
    v.cup=physics_.bodies[0].center;
    v.gaze=resident_+yaw({0,1.47f,2.6f},facing_);
    v.engaged=task_.request.id!=0;
    const auto a=task_.request.action;
    const float elapsed=static_cast<float>(task_.elapsed);
    const float duration=std::max(1.f,static_cast<float>(task_.duration));
    const float active=smooth(elapsed/20)*smooth((duration-elapsed)/19);
    if(task_.next<task_.route.size()) v.pose=Pose::Walking;
    else if((a==A::Sleep || a==A::Nap || a==A::LieAwake) && elapsed>0) {
        v.pose=Pose::Resting; v.restBlend=active;
    } else if((a==A::Blanket || a==A::Cushion || a==A::Bedding || a==A::Eyes) && elapsed>0) {
        v.pose=Pose::Sitting; v.seatBlend=active*.88f;
        if(a==A::Blanket || a==A::Cushion || a==A::Bedding) {
            v.tuck=smooth((elapsed-19)/25)*smooth((duration-elapsed)/21);
            v.gaze={-1.44f,.69f,-.38f};
        }
    } else if(a==A::Toilet && !classic_ && elapsed>0) {
        v.pose=Pose::Sitting; v.seatBlend=active;
    } else if(a==A::Stretch && elapsed>0) {
        v.pose=Pose::Stretching; v.stretchBlend=active;
    } else if((a==A::Read || a==A::Family || a==A::Letter || a==A::Diary || a==A::Choose) && elapsed>0) {
        v.pose=Pose::Reading; v.readBlend=active;
        v.held=elapsed>=17 && elapsed<duration-17 ? (a==A::Family || a==A::Letter ? Held::Letter :
            a==A::Diary ? Held::Diary : Held::Book) : Held::None;
        v.gaze=resident_+yaw({0,1.09f,.36f},facing_);
    }
    v.hip=resident_+Vec{0,.93f,0};
    v.mouth=resident_+yaw({0,1.456f-.075f*v.weariness,.142f+.075f*v.weariness},facing_);
    if(drinkAction(a) && elapsed>0) {
        const bool soup=a==A::Soup;
        const Vec landing=cupRest+Vec{0,.115f*(v.cupScale-1),0};
        const float progress=elapsed/duration;
        const Vec start=soup ? bowlRest : task_.propStart;
        v.soupVisible=soup; v.bowl=bowlRest;
        const float take=smooth((progress-.08f)/.21f);
        const float lift=smooth((progress-.29f)/.23f);
        const float down=smooth((progress-.68f)/.21f);
        const float tilt=smooth((progress-.44f)/.14f)*smooth((.77f-progress)/.11f);
        const float tip=-.76f*tilt;
        v.cupTip=soup ? 0 : tip;
        v.soupTip=soup ? tip : 0;
        v.bend+=.11f*smooth((progress-.24f)/.25f)*smooth((.9f-progress)/.13f);
        v.mouth+=yaw({0,-.076f*lift*(1-down),.10f*lift*(1-down)},v.facing);
        const Vec atMouth=v.mouth-pitch(soup ? Vec{0,.058f,-.076f} : Vec{0,.113f,-.053f}*v.cupScale,tip);
        const Vec up=lerp(start,atMouth,lift);
        if(progress>=.29f && progress<=.89f) {
            if(soup) v.bowl=lerp(up,bowlRest,down);
            else {
                v.cup=lerp(up,landing,down);
                physics_.hold(0,v.cup);
                heldCup_=true;
            }
            v.held=soup ? Held::Bowl : Held::Cup;
            v.rightContact=true;
        } else if(heldCup_) {
            physics_.hold(0,landing);
            physics_.release(0);
            heldCup_=false;
        }
        const float letGo=1-smooth((progress-.89f)/.10f);
        v.rightGrip=take*letGo;
        v.hand=thirstyHand(v,v.rightGrip);
        v.gaze=lerp(soup ? v.bowl : v.cup,v.mouth,tilt);
        if(start.y<.55f) { v.bend+=.54f*take*(1-lift); v.seatBlend=.46f*take*(1-lift); }
    }
    if(a==A::Meal && active>.1f && !choreography_) {
        v.readBlend=.35f*active;
        v.held=Held::Bowl;
        v.gaze=resident_+yaw({0,1.12f,.36f},facing_);
        v.rightGrip=.5f*smooth(std::sin(elapsed*.08f)*.5f+.5f)*active;
        v.hand=lerp(resident_+yaw({.32f,1.06f,.28f},facing_),v.mouth,v.rightGrip);
    }
    if(!v.engaged && visit_.stage==Stage::Idle) {
        if(illness_>4900) {
            v.cue=Cue::Ill; v.cueAmount=saturate((illness_-4900)/3600.f);
        } else if(need(N::Hydration)<5900 && need(N::Hydration)<need(N::Food)+1500) {
            v.cue=Cue::Thirst; v.cueAmount=saturate((5900-need(N::Hydration))/4500.f);
            v.gaze=lerp(v.gaze,v.cup,saturate(v.cueAmount*1.8f));
        } else if(need(N::Food)<4250) {
            v.cue=Cue::Hunger; v.cueAmount=saturate((4250-need(N::Food))/3500.f);
        } else if(need(N::Sleep)<4900) {
            v.cue=Cue::Drowsy; v.cueAmount=saturate((4900-need(N::Sleep))/4000.f);
        } else if(need(N::Warmth)<4100) {
            v.cue=Cue::Cold; v.cueAmount=saturate((4100-need(N::Warmth))/3400.f);
        }
    }
    if(visit_.stage!=Stage::Idle) {
        Vec anchor{std::clamp(resident_.x+.66f,-2.2f,2.30f),0,std::clamp(resident_.z+.46f,-1.0f,1.9f)};
        if(anchor.x>.78f && anchor.x<1.9f && anchor.z>-.34f && anchor.z<.69f) anchor.z=.69f;
        const Vec pass{2.26f,0,1.0f};
        const Vec corridor{2.48f,0,-1.27f};
        const auto entry=[&](float progress) {
            if(progress<.32f) return lerp(exitDoor,corridor,smooth(progress/.32f));
            if(progress<.70f) return lerp(corridor,pass,smooth((progress-.32f)/.38f));
            return lerp(pass,anchor,smooth((progress-.70f)/.30f));
        };
        const float p=visit_.stage==Stage::Approaching ? saturate((visit_.elapsed-56.f)/124.f) :
            (visit_.stage==Stage::Leaving ? 1-saturate(visit_.elapsed/116.f) : 1.f);
        v.staff=entry(p);
        v.staffVisible=visit_.stage!=Stage::Approaching || visit_.elapsed>55;
        v.door=(visit_.stage==Stage::Approaching ? smooth((visit_.elapsed-48.f)/27.f)*smooth((134.f-visit_.elapsed)/29.f) :
            (visit_.stage==Stage::Leaving ? smooth((visit_.elapsed-68.f)/30.f) : 0))*1.26f;
        const Vec staffAim=(visit_.stage==Stage::Leaving ? exitDoor : resident_)-v.staff;
        v.staffFacing=std::atan2(staffAim.x,staffAim.z);
        if(visit_.stage==Stage::Assessment || visit_.stage==Stage::Treatment) {
            const Vec toward=unit(v.staff-resident_);
            v.showingAid=visit_.aid;
            v.medicalContact=.28f;
            if(visit_.stage==Stage::Treatment) {
                const bool two=visit_.secondary!=Aid::None;
                const bool second=two && visit_.elapsed>=70;
                const float start=second ? 70.f : 0.f, end=two && !second ? 70.f : 125.f;
                const float fade=two ? 14.f : 35.f;
                v.medicalContact=smooth((visit_.elapsed-start)/fade)*smooth((end-visit_.elapsed)/fade);
                if(second) v.showingAid=visit_.secondary;
            }
            v.support=resident_+toward*.31f+Vec{0,1.15f,0};
            if(v.showingAid==Aid::Water) {
                v.support=lerp(v.support,v.mouth+toward*.12f+Vec{0,-.089f,0},v.medicalContact);
                v.bend+=.10f*v.medicalContact;
            }
            v.gaze=v.staff+Vec{0,1.56f,0};
        }
    }
    if(expanded_ && shift_.stage!=ShiftStage::None) {
        const float p=shiftTravel();
        if(shift_.stage==ShiftStage::Departing || shift_.stage==ShiftStage::Returning) {
            v.pose=Pose::Walking; v.step=float(tick_-shift_.stageSince)*.39f;
            v.door=shift_.stage==ShiftStage::Departing ? 1.25f*smooth(p*4) : 1.25f*(1-smooth((p-.73f)*4));
        }
        if(visit_.worksite!=A::Count && visit_.stage!=Stage::Idle) {
            const float doctorWalk=visit_.stage==Stage::Approaching ? smooth((visit_.elapsed-30.f)/108.f) :
                visit_.stage==Stage::Leaving ? (1-smooth(visit_.elapsed/122.f)) : 1.f;
            v.staff=lerp(Vec{2.6f,0,-1.7f},Vec{.56f,0,.08f},doctorWalk);
            v.staffFacing=visit_.stage==Stage::Leaving ? 2.02f : -1.8f;
            v.staffVisible=doctorWalk>0;
            v.support={.24f,1.13f,.18f};
        }
    }
    if(choreography_) updateCareVisual(v);
    if(progressive_) updateRoutineVisual(v);
    v.gait=mix(view_.gait,v.pose==Pose::Walking ? 1.f : 0.f,v.pose==Pose::Walking ? .27f : .23f);
    view_=v;
}
void Game::step() {
    if(phase_!=Phase::Playing) return;
    previous_=view_;
    ++tick_;
    if(enterprise_) updateEnterprise();
    if(communal_) updatePrison();
    if(atlas_.enabled) {tickOperationBoard();tickPrisonMap();}
    if(operations_ && service_.destination>=0) updateTravel();
    if(refinedServices() && !atlas_.outside) updateWorkCall();
    if(registrationRounds() && !atlas_.outside) updateRegistrationRound();
    if(!actionQueue_.empty()) updateActionQueue();
    updateTask();
    updateVisit();
    if(encounters_.trainingEnd) updateTraining();
    if(tick_%minuteSteps()==0) {
        updateBody();
        if(plan_.enabled && !plan_.live) updateCrew();
        if(field_.enabled) fieldMinute();
        if(deathSentence_) {
            const auto minutes=(sentenceSteps()-tick_)/minuteSteps();
            if(minutes==60 || minutes==15) {
                log(Kind::DeadlineNotice,{},int(minutes));
                speak("scene",minutes==60 ? "deadline_hour" : "deadline_quarter","any","Duty desk",true);
            }
        }
    }
    hinge_.step(window_ ? hinge_.maximum : hinge_.minimum,fixedStep);
    physics_.step(fixedStep);
    updateVisual();
    // Completed treatment applies on this tick before health changes. Death takes priority over expiry.
    if(deathSentence_ && tick_>=sentenceSteps()) {
        health_=0;
        finish(Phase::Executed);
        return;
    }
    if(!health_) finish(Phase::Dead);
    else if(encounters_.maze && field_.clock.enabled) districtBeat();
    else if(encounters_.maze && encounters_.duel<0 && tick_-encounters_.lastBeat>=(plan_.live ? std::max(17,37-fieldSecurity()) : 36)) mazeTurn(4);
    else if(escapeRoute_>=0) resolveEscape();
    if(phase_==Phase::Playing && tick_>=sentenceSteps()) { escapeRoute_=-1; finish(Phase::Released); }
}
void Game::finish(Phase result) {
    if(atlas_.board.enabled && atlas_.board.stage==OperationStage::Active && result!=Phase::Escaped)
        settleOperationBoard(false,result==Phase::Dead);
    if((result==Phase::Dead || result==Phase::Executed) && (atlas_.outside || atlas_.room>=0))
        mapFeed(FeedAction::Dead);
    if(plan_.live) {if(field_.enabled && result!=Phase::Escaped) observeField();settleCrew(result==Phase::Escaped);plan_.live=false;}
    ending_={tick_,Death::None,visit_.stage,view_};
    if(result==Phase::Executed) ending_.death=Death::Execution;
    if(result==Phase::Dead) {
        if(crisisDeath_) ending_.death=Death::MentalCrisis;
        else if(visit_.stage==Stage::Approaching) ending_.death=Death::Approaching;
        else if(visit_.stage!=Stage::Idle) ending_.death=Death::Bedside;
        else if(view_.pose==Pose::Resting && view_.restBlend>.35f) ending_.death=Death::Resting;
        else ending_.death=atWork() ? Death::Workplace : Death::Alone;
    }
    if(task_.request.id) {
        logRest();
        if(progressive_ && routine(task_.request.action).site!=Site::None && task_.elapsed>0)
            log(Kind::RoutinePaused,task_.request,int(task_.elapsed/minuteSteps()));
        log(Kind::Interrupted,task_.request);
    }
    if(pending_) log(Kind::Interrupted,*pending_,1);
    actionQueue_.clear();
    if(visit_.stage!=Stage::Idle) {
        log(Kind::VisitInterrupted,visit_.request,static_cast<int>(visit_.stage));
        log(Kind::Interrupted,visit_.request);
    }
    phase_=result;
    auto addFragment=[&](std::string_view subject,unsigned salt) {
        const auto& part=fragment(subject,salt);
        reportLines_.push_back(part.id);
        remember(part.id);
    };
    if(result==Phase::Dead) {
        if(atWork()) log(Kind::WorkDeath,{shift_.job,0});
        else if(expanded_ && shift_.job!=A::Count) log(Kind::TransitDeath,{shift_.job,0});
        log(Kind::Died,{},static_cast<int>(ending_.death));
        if(!atWork()) switch(ending_.visit) {
            case Stage::Approaching: addFragment("approach",2); break;
            case Stage::Assessment: addFragment("bedside",3); break;
            case Stage::Treatment: addFragment("after_assess",4); break;
            case Stage::Leaving: addFragment("after_aid",5); break;
            default:
                addFragment("absent",6);
                if(escapeRoute_<0 && !atWork()) addFragment(ending_.death==Death::Resting ? "resting" : "alone",7);
                break;
        }
        subtitle_={};
    } else if(result==Phase::Executed) {
        log(Kind::Executed); log(Kind::Died,{},int(Death::Execution));
        subtitle_={"","Duty desk","The deadline passed with Eli in custody. The execution was recorded.",tick_+240};
    } else if(result==Phase::Escaped) {
        log(Kind::Escaped,{},escapeRoute_);
        if(deathSentence_) speak("scene","escaped_order","any","Eli",true);
        else subtitle_={"","Eli","I can feel the wind on both sides of my face.",tick_+300};
    } else {
        log(Kind::Released);
        addFragment("discharge",8);
        speak("scene","release","any","Eli",true);
    }
}
void Game::advance(Tick steps) {
    for(Tick i=0;i<steps && phase_==Phase::Playing;++i) step();
}
Visual Game::interpolated(float alpha) const {
    if(isTerminal(phase_)) return ending_.visual;
    Visual v=view_;
    v.resident=lerp(previous_.resident,v.resident,alpha);
    v.staff=lerp(previous_.staff,v.staff,alpha);
    v.cup=lerp(previous_.cup,v.cup,alpha);
    if(previous_.soupVisible && v.soupVisible) v.bowl=lerp(previous_.bowl,v.bowl,alpha);
    v.gaze=lerp(previous_.gaze,v.gaze,alpha);
    v.hip=lerp(previous_.hip,v.hip,alpha);
    v.mouth=lerp(previous_.mouth,v.mouth,alpha);
    v.support=lerp(previous_.support,v.support,alpha);
    v.facing=angleLerp(previous_.facing,v.facing,alpha);
    v.staffFacing=angleLerp(previous_.staffFacing,v.staffFacing,alpha);
    v.gesture=mix(previous_.gesture,v.gesture,alpha);
    v.window=mix(previous_.window,v.window,alpha);
    v.door=mix(previous_.door,v.door,alpha);
    v.step=mix(previous_.step,v.step,alpha);
    v.gait=mix(previous_.gait,v.gait,alpha);
    v.bend=mix(previous_.bend,v.bend,alpha);
    v.cupTip=mix(previous_.cupTip,v.cupTip,alpha);
    v.soupTip=mix(previous_.soupTip,v.soupTip,alpha);
    v.tuck=mix(previous_.tuck,v.tuck,alpha);
    v.seatBlend=mix(previous_.seatBlend,v.seatBlend,alpha);
    v.restBlend=mix(previous_.restBlend,v.restBlend,alpha);
    v.readBlend=mix(previous_.readBlend,v.readBlend,alpha);
    v.stretchBlend=mix(previous_.stretchBlend,v.stretchBlend,alpha);
    v.medicalContact=mix(previous_.medicalContact,v.medicalContact,alpha);
    v.rightGrip=mix(previous_.rightGrip,v.rightGrip,alpha);
    v.care=blendCare(previous_.care,v.care,alpha);
    v.routine=blendRoutine(previous_.routine,v.routine,alpha);
    v.hand=v.rightGrip>0 && drinkAction(task_.request.action) ? thirstyHand(v,v.rightGrip) : lerp(previous_.hand,v.hand,alpha);
    return v;
}

std::string timestamp(Tick tick,Tick scale) {
    const auto absolute=480+tick/scale;
    std::ostringstream s;
    s<<"Day "<<absolute/1440+1<<"  "<<std::setfill('0')<<std::setw(2)<<(absolute/60)%24
        <<':'<<std::setw(2)<<absolute%60;
    return s.str();
}
std::string Game::clock() const { return timestamp(tick_,minuteSteps()); }
std::string aidWords(Aid aid) {
    switch(aid) {
        case Aid::Water: return "helped him drink water";
        case Aid::Food: return "helped him with food";
        case Aid::Bedding: return "adjusted his bedding";
        case Aid::Listening: return "stayed with him and listened";
        case Aid::Rest: return "helped him rest and recover some strength";
        default: return "";
    }
}
std::string Game::conditionWords() const {
    if(phase_==Phase::Executed) return "Eli remained in custody when his execution deadline arrived.";
    if(phase_==Phase::Dead && atWork()) return "Eli died at the "+std::string(jobInfo(shift_.job).room)+".";
    if(phase_==Phase::Dead) return "He stopped responding and died.";
    if(health_<2450) return "He was gravely weak.";
    if(health_<4850) return "He was weak and needed ongoing care.";
    if(illness_>5200) return "He remained visibly unwell.";
    if(illness_>500) return "He was still unwell but able to respond.";
    if(need(N::Hydration)<3000) return "He still needed water.";
    if(need(N::Food)<2700) return "He still needed food.";
    if(need(N::Sleep)<2000) return "He still needed sleep.";
    if(shaken_>2500) return "His immediate condition had improved, though he remained shaken.";
    return "His condition was stable.";
}
std::string Game::eventText(const Event& e) const {
    const std::string label=e.action==A::Count ? "" : refinedServices() && e.action==A::Canteen ?
        "Stock the canteen" : info(e.action).label;
    switch(e.kind) {
        case Kind::RoutineArrival: return "Reached the "+std::string(siteName(Site(e.detail)))+" for "+label+".";
        case Kind::RoutinePaused: return label+" stopped at the "+std::string(siteName(routine(e.action).site))+
            (e.detail>0 ? " after "+std::to_string(e.detail)+" game minutes." : " just after arriving.");
        case Kind::RoutineDone: return "Eli "+std::string(routine(e.action).evidence)+".";
        case Kind::TierUnlocked: return std::string(progressName(e.detail))+" unlocked.";
        case Kind::SupplyUsed: return label+" used one of the allotted "+supplies[e.detail].name+".";
        case Kind::CellImproved: {
            const auto& upgrade=cellUpgrades.at(e.detail);
            return std::string("Installed ")+upgrade.name+" for "+std::to_string(upgrade.price)+" credits.";
        }
        case Kind::SupplyBought: return std::string("Bought two units of ")+supplies[e.detail].name+".";
        case Kind::CareArrival: {
            switch(stationFor(e.action).fixture) {
                case Fixture::Dining: return "Reached the dining table.";
                case Fixture::Washbasin: return "Reached the washbasin.";
                case Fixture::Toilet: return "Reached the toilet.";
                case Fixture::Wardrobe: return "Reached the clothes cabinet.";
                default: return "Reached the activity area.";
            }
        }
        case Kind::MealServed:
            if(e.action==A::Fruit) return "Set an apple on the tray at the dining table.";
            if(e.action==A::Oats) return "Set out a bowl of oats.";
            return "Uncovered the tray at the dining table.";
        case Kind::MealBite: return e.detail==bitesPerMeal ? "Finished the portion on the tray." :
            "Took bite "+std::to_string(e.detail)+" of "+std::to_string(bitesPerMeal)+".";
        case Kind::TapOpened: return "Opened the washbasin tap.";
        case Kind::FaceRinsed: return "Rinsed his face with water from the basin.";
        case Kind::HandsWashed: return "Rubbed and rinsed his hands at the basin.";
        case Kind::TowelUsed: return e.action==A::Hands ? "Dried his hands and returned the towel to its hook." :
            "Dried his face and returned the towel to its hook.";
        case Kind::ToiletSeated: return "Sat on the toilet.";
        case Kind::ToiletFlushed: return "Flushed the toilet.";
        case Kind::ShirtFetched: return "Took a clean shirt from the cabinet.";
        case Kind::ShirtStowed: return "Put the old shirt in the laundry hamper.";
        case Kind::ShiftDeparture: return "Left the cell for "+label+".";
        case Kind::ShiftArrival: return "Arrived at the "+std::string(jobInfo(e.action).room)+".";
        case Kind::ShiftReturn: return "Returned to the cell after "+label+".";
        case Kind::ShiftStopped: return e.detail==1 ? label+" ended early for emergency care." : label+" ended early.";
        case Kind::WorkDeath: return "Eli died at the "+std::string(jobInfo(e.action).room)+".";
        case Kind::TransitDeath: return "Eli died in transit during the assignment to "+std::string(jobInfo(e.action).room)+".";
        case Kind::AwakeRest: return "Lay down for "+std::to_string(e.detail)+" minutes without falling asleep.";
        case Kind::DeadlineNotice: return "Duty desk announced "+std::to_string(e.detail)+" minutes until the execution deadline.";
        case Kind::ExecutionScheduled: return "Death sentence entered. Execution scheduled for "+timestamp(sentenceSteps(),minuteSteps())+".";
        case Kind::Executed: return "Execution carried out at the scheduled deadline.";
        case Kind::EscapeReturned: return "Attempt failed. Eli returned to custody under the original execution order.";
        case Kind::Withdrew: return "Eli withdrew from the attempt and returned to custody.";
        case Kind::EscapeDecision: {
            constexpr const char* choices[]={"Eli chose a cautious solitary bid.","Eli pressed on alone despite fatigue.","Eli abandoned the solitary bid.",
                "Eli chose to leave the group.","Eli chose to stay with the group.","Eli abandoned the group bid.",
                "Eli refused a violent confrontation.","Eli chose to risk a fatal confrontation.","Eli surrendered."};
            return choices[e.detail];
        }
        case Kind::EscapeBid: return std::string(escapeNames[e.detail])+" attempted.";
        case Kind::Escaped: return "Eli escaped custody.";
        case Kind::Extension: return "Attempt failed. Sentence extended by "+std::to_string(e.detail)+" days.";
        case Kind::OfficerDied: return "Eli killed a police officer during the confrontation.";
        case Kind::PoliceForce: return "Police used lethal force during the attempt.";
        case Kind::EscapeDeath: return "Eli died during the police response.";
        case Kind::ToiletResult: {
            constexpr const char* facts[]={"Toilet visit ended without passing urine or stool.","Passed urine.","Passed stool.","Passed urine and stool."};
            return facts[e.detail];
        }
        case Kind::Garment: {
            if(operations_) return "Changed into "+std::string(garments.at(e.detail).name)+".";
            constexpr const char* names[]={"ochre work shirt","blue issue shirt","personal green overshirt"};
            return std::string("Changed into the ")+names[e.detail]+".";
        }
        case Kind::Rested: return std::string(e.action==A::Nap ? "Napped for " : "Slept for ")+std::to_string(e.detail)+" game minutes.";
        case Kind::ShopSchedule: return "The canteen posted the hours for week "+std::to_string(e.detail+1)+".";
        case Kind::ShopEntered: return "Visited the canteen.";
        case Kind::TradeItem: return std::string("Bought ")+tradeItems.at(e.detail).name+".";
        case Kind::Permit: return "Opened "+label+" with a "+std::to_string(e.detail)+" credit permit.";
        case Kind::Quota: return operations_ ? "Obtained a priority chit for the registration desk." : "Obtained an extra work shift for today.";
        case Kind::TheftStarted: case Kind::TheftTaken: case Kind::TheftCaught: {
            const auto item=e.detail>=128 ? lootName({LootType((e.detail-128)/32),(e.detail-128)%32,0}) :
                std::string_view(tradeItems.at(e.detail).name);
            const auto action=e.kind==Kind::TheftStarted ? "Risked taking " : e.kind==Kind::TheftTaken ? "Took " : "Caught taking ";
            return action+std::string(item)+".";
        }
        case Kind::DailyNotice: return "The duty desk posted the timetable for Day "+std::to_string(e.detail+1)+".";
        case Kind::ShiftBooked: return "Confirmed "+label+" for tomorrow.";
        case Kind::ShiftMissed: return "Eli missed the scheduled start for "+label+".";
        case Kind::FacilityClosed: return std::string("Outdoor and shared activities suspended after ")+
            std::array{"a fire alarm", "a riot", "an emergency maintenance closure"}.at(e.detail)+".";
        case Kind::EnteredDining: return "Entered the dining hall.";
        case Kind::EnteredCommon: return "Entered the common area.";
        case Kind::QueuedMeal: return "Joined the meal queue.";
        case Kind::FoodServed: return std::string("Served ")+foods.at(e.detail).name+".";
        case Kind::FoodBought: return std::string("Packed ")+foods.at(e.detail).name+" for later.";
        case Kind::AteFood: return std::string("Ate ")+foods.at(e.detail).name+".";
        case Kind::PostedLetter: return "Paid one credit to send the letter.";
        case Kind::Social: return std::string(std::array{"Talked with ","Played with ","Exchanged information with ","Took food from "}.at(e.detail/32))+
            (e.participant.empty() ? personName(e.detail%32) : e.participant)+".";
        case Kind::SocialIncident: {
            const int base=community_ ? 64 : 32;
            return (e.participant.empty() ? personName(e.detail%base) : e.participant)+
                std::array{" hurt Eli during a dispute.", " verbally abused Eli.", " took or tried to take Eli's belongings.", " caught Eli reaching for their belongings."}.at(e.detail/base);
        }
        case Kind::SocialReport: {
            const int base=community_ ? 64 : 32;
            return "The duty office "+std::string(e.detail>=base ? "upheld" : "could not verify")+
                " Eli's report about "+(e.participant.empty() ? personName(e.detail%base) : e.participant)+".";
        }
        case Kind::HeardInformation: return "Heard an estimate about "+std::string(infoNames.at(e.detail/64))+" from "+(e.participant.empty() ? personName(e.detail%64) : e.participant)+". "+e.note;
        case Kind::SharedInformation: return "Gave "+(e.participant.empty() ? personName(e.detail%64) : e.participant)+" an estimate about "+infoNames.at(e.detail/64)+".";
        case Kind::PersonalExchange: return "Exchanged an item with "+(e.participant.empty() ? personName(e.detail) : e.participant)+".";
        case Kind::MeetPrivately: return "Met with "+(e.participant.empty() ? personName(e.detail) : e.participant)+" away from the group.";
        case Kind::SocialConfrontation:
            return e.detail>=128 ? "A confrontation involving "+(e.participant.empty() ? personName(e.detail%64) : e.participant)+" was fatal." :
                "A confrontation with "+(e.participant.empty() ? personName(e.detail%64) : e.participant)+" was recorded.";
        case Kind::DisciplinaryExtension: return "The duty office added "+std::to_string(e.detail)+" days to the sentence after the incident.";
        case Kind::CapitalRuling: return "A capital ruling replaced the release date with an execution deadline.";
        case Kind::RivalTookItem: return (e.participant.empty() ? personName(e.detail) : e.participant)+" reached the same item first.";
        case Kind::WorkSubmitted: return "Filed an application for "+label+". The duty desk is still reviewing the pool.";
        case Kind::FalseEmergency: return e.detail ? "An unsupported emergency call drew a fine of "+std::to_string(e.detail)+" credits." :
            "An unsupported emergency call drew a disciplinary warning.";
        case Kind::WorkInformation: return "Asked "+personName(e.detail)+" about the application pool for "+label+".";
        case Kind::WorkDeclined: return "The duty desk declined the application for "+label+".";
        case Kind::WorkCovered: return "Officers covered "+label+" at an additional cost to the prison.";
        case Kind::JobPractice: return e.detail ? "Completed "+label+" and gained related experience." : label+" ended incomplete. Related skill slipped.";
        case Kind::LaundryOut: return "The laundry crew took the bucket.";
        case Kind::LaundryBack: return "Clean clothes were returned to the locker.";
        case Kind::RubbishTaken: return "The waste crew took the cell bin.";
        case Kind::RubbishBack: return "The waste crew returned an empty bin.";
        case Kind::WasteLoose: return "Left uncollected waste on the cell floor.";
        case Kind::ServicePerk:
            return !e.detail ? (e.action==A::Kitchen ? "The kitchen finished preparing the meal service." : e.action==A::Repair ?
                "The maintenance crew cleared the shower block to open." : "The stockroom crew replenished the shop.") :
                (e.action==A::Kitchen ? "Kitchen perk / "+std::string(foods.at(e.detail-1).name) : "Restock perk / "+std::string(properties.at(e.detail-1).name))+".";
        case Kind::ClothesBought: return "Bought "+std::string(garments.at(e.detail).name)+".";
        case Kind::ClinicShared: return "Received a clinic copy through "+personName(e.detail)+".";
        case Kind::NoteDiscarded: return "Removed a clinic note from the locker.";
        case Kind::BladderAccident: return e.detail ? "Eli had a bladder accident in public. Staff logged a minor violation." : "Eli had a bladder accident in the cell.";
        case Kind::FloorCleaned: return "Cleaned the cell floor.";
        case Kind::CustodyObserved: return personName(e.detail)+" was caught and escorted away.";
        case Kind::WagesOwed: return label+" has "+std::to_string(e.detail)+" credits awaiting funding.";
        case Kind::WagesPaid: return "The duty office paid "+std::to_string(e.detail)+" delayed credits for "+label+".";
        case Kind::Fine: return e.detail<0 ? "Eli was injured during disciplinary custody. Health fell by "+std::to_string(-e.detail/100)+"%." :
            "Disciplinary fine of "+std::to_string(e.detail)+" credits.";
        case Kind::ShoppingBan: return "Shopping suspended for "+std::to_string(e.detail)+" game minutes.";
        case Kind::RationsLost: return "Free portions limited to "+std::to_string(e.detail)+" until midnight.";
        case Kind::Isolation: return "Transferred to the holding booth for "+std::to_string(e.detail)+" game minutes.";
        case Kind::IsolationEnded: return "Returned from the holding booth.";
        case Kind::Crisis: return "Eli asked for help during a psychological crisis.";
        case Kind::CrisisEased: return "Medical staff were present as the immediate crisis eased.";
        case Kind::ShiftQuality: {
            const int units=e.detail/1000, errors=e.detail%1000, total=unitsPerBatch(e.action)*3;
            const auto& lines=writing_->workPayNotes[units==0 ? 0 : errors>0 ? 2 : units<total ? 1 : 3];
            const bool night=outsideDaylight(float((480+e.tick/minuteSteps())%1440)/60.f)<.16f;
            return label+" handed in "+std::to_string(units)+" of "+std::to_string(total)+" work units with "+
                std::to_string(errors)+(errors==1 ? " correction. " : " corrections. ")+
                (night ? "The shift settled after dark. " : "")+lines[(seed_+e.request)%lines.size()];
        }
        case Kind::ShiftPay: {
            std::string pay=label+" earned "+std::to_string(e.detail/16)+" credits.";
            if(e.detail%16) pay+=" Issued "+std::string(properties[e.detail%16-1].name)+".";
            return pay;
        }
        case Kind::Purchase: return std::string("Bought ")+properties[e.detail].name+" for "+std::to_string(properties[e.detail].price)+" credits.";
        case Kind::Begin: return "Sentence began.";
        case Kind::RegistrationVisit: return personName(e.detail)+" brought tomorrow's work application to Eli's cell.";
        case Kind::RegistrationCollected: return "The officer collected Eli's completed work form.";
        case Kind::RegistrationPassed: return "The officer moved on without a form from Eli.";
        case Kind::WorkCalled: return (e.detail>=0 ? personName(e.detail) : "The duty desk")+" came to collect Eli for "+label+".";
        case Kind::WorkDiscipline: return label+(e.detail<0 ? " was refused." : " was left early.")+
            " The duty desk restricted work applications."+ (std::abs(e.detail)>1 ? " A fine was issued." : "");
        case Kind::TrayCollected: return "Collected the chosen dishes on one tray.";
        case Kind::TableChosen: return "Took the tray to Table "+std::to_string(e.detail+1)+".";
        case Kind::QueueLeft: return "Eli stepped out of the meal line.";
        case Kind::ActionQueued: return activityName(ActivityOrder::decode(e.detail))+" added to the action queue.";
        case Kind::QueueRemoved: return activityName(ActivityOrder::decode(e.detail))+" removed from the action queue.";
        case Kind::QueueSkipped: return activityName(ActivityOrder::decode(e.detail))+" was skipped. "+e.note;
        case Kind::DiningStopped: return std::string("Eli stopped eating ")+foods.at(e.detail).name+".";
        case Kind::Requested: return label+" requested.";
        case Kind::Accepted: return label+" accepted.";
        case Kind::Deferred: return label+(e.detail==1 ? " deferred while a visit was active." : " deferred.");
        case Kind::Declined: return label+(e.detail==1 ? " declined; a visit was active." :
            (e.detail==3 ? " declined; the setting was already in effect." : " declined."));
        case Kind::Interrupted: return label+(e.detail==1 ? " deferred request canceled." : " interrupted.");
        case Kind::Completed:
            if(e.action==A::Meal) return e.detail==1 ? "Meal service completed." : "Meal eaten.";
            if(e.action==A::Water) return "Water drunk.";
            if(e.action==A::Soup) return "Soup drunk.";
            if(e.action==A::Tea) return "Tea drunk.";
            return label+" completed.";
        case Kind::MildOnset: return "Signs of illness began.";
        case Kind::SevereOnset: return e.detail ? "Illness worsened." : "Signs of severe illness began.";
        case Kind::Stabilized: return "Severe symptoms eased.";
        case Kind::Recovered: return "Signs of illness resolved.";
        case Kind::Called: return e.detail ? "Emergency medical staff called to the "+std::string(jobInfo(A(e.detail-1)).room)+"." : "Medical staff called.";
        case Kind::Arrived: return e.detail ? "Medical staff reached the "+std::string(jobInfo(A(e.detail-1)).room)+"." : "Medical staff arrived.";
        case Kind::Assessed: return "Assessment completed.";
        case Kind::Treated: {
            auto phrase=aidWords(static_cast<Aid>(e.detail));
            return "Medical staff "+phrase+".";
        }
        case Kind::Departed: return "Medical staff left.";
        case Kind::VisitInterrupted:
            return static_cast<Stage>(e.detail)==Stage::Treatment ? "Planned care interrupted." :
                static_cast<Stage>(e.detail)==Stage::Leaving ? "Visit ended after completed care." :
                static_cast<Stage>(e.detail)==Stage::Assessment ? "Assessment interrupted." :
                "Visit interrupted before arrival.";
        case Kind::Released: return "Sentence expired. Release recorded.";
        case Kind::Died: return "Death recorded.";
    }
    return "";
}

std::string Game::report() const {
    if(enterprise_ && (phase_==Phase::Dead || phase_==Phase::Executed)) return doctorSummary();
    if(enterprise_) return phase_==Phase::Escaped ? "ESCAPE RECORDED\nEli left custody.\n"+clock() :
        phase_==Phase::Released ? "RELEASE RECORDED\nEli completed the sentence.\n"+clock() : medicalReport();
    std::ostringstream out;
    out<<(phase_==Phase::Executed ? "EXECUTION REPORT" : phase_==Phase::Escaped ? "ESCAPE REPORT" : phase_==Phase::Dead ? "DEATH REPORT" : (phase_==Phase::Released ? "CLOSING REPORT" : "DUTY REPORT"))
        <<"\nEli Mercer\n"<<clock()<<"\n\n";
    if(plan_.enabled && plan_.runs && phase_==Phase::Escaped) out<<plan_.notice<<"\n\n";
    const auto lastTreatment=std::find_if(events_.rbegin(),events_.rend(),[](const Event& e){
        return e.kind==Kind::Treated;
    });
    for(std::size_t i=0;i<reportLines_.size();++i) {
        const auto row=std::find_if(writing_->lines().begin(),writing_->lines().end(),[&](const Line& l){
            return l.id==reportLines_[i];
        });
        if(i) out<<' ';
        if(row->subject=="after_aid" && lastTreatment!=events_.rend())
            out<<replaceAid(row->words,aidWords(static_cast<Aid>(lastTreatment->detail)));
        else out<<row->words;
    }
    if(!reportLines_.empty()) out<<"\n\n";
    if(deathSentence_) {
        out<<"Sentence: death sentence. Scheduled deadline: "<<timestamp(sentenceSteps(),minuteSteps())<<".\n";
        if(phase_==Phase::Executed) out<<"I reviewed the duty log. It records that Eli remained in custody at the deadline and was executed.\n\n";
        else if(phase_==Phase::Playing) out<<"Time left to escape: "<<deadlineCountdown()<<".\n\n";
    }
    if(phase_==Phase::Escaped) out<<"I reviewed the duty log. It records that Eli escaped custody.\n\n";
    if(days_!=initialDays_) out<<"Original sentence: "<<initialDays_<<" days. Additional days imposed: "<<days_-initialDays_<<".\n";
    const Tick elapsed=tick_/minuteSteps();
    out<<"Time served: "<<elapsed/1440<<"d "<<(elapsed/60)%24<<"h "<<elapsed%60
        <<"m of "<<days_<<(days_==1 ? " day." : " days.")<<"\n";
    if(phase_!=Phase::Executed) out<<(phase_==Phase::Playing ? "Current condition: " : "Final condition: ")<<conditionWords()<<"\n";
    if(phase_==Phase::Dead && escapeRoute_>=0) out<<"The duty log records his death during an escape attempt.\n";
    else if(phase_==Phase::Dead && atWork()) {
        out<<"Workplace: "<<jobInfo(shift_.job).room<<". ";
        if(ending_.visit==Stage::Idle) out<<"I reconstructed his condition from the workshop duty log.";
        else if(ending_.visit==Stage::Approaching) out<<"I was travelling to the workroom when the duty log recorded his death.";
        else if(ending_.visit==Stage::Assessment) out<<"I reached him at the worksite. He died during my assessment.";
        else if(ending_.visit==Stage::Treatment) out<<"I completed my assessment at the worksite. He died while care was in progress.";
        else if(lastTreatment!=events_.rend()) out<<"I "<<aidWords(Aid(lastTreatment->detail))<<" at the worksite. He died after that intervention.";
        out<<"\n";
    } else if(phase_==Phase::Dead) out<<"Recorded circumstances: death "<<stageWords(ending_.visit)<<".\n";
    if(hasMedicalReport()) {
        out<<"\nMedical visits\n";
        unsigned number=0;
        for(const auto& record:medicalRecords_) {
            out<<"Visit "<<++number<<" / ";
            writeMedicalVisit(out,record);
            out<<"\n";
        }
    }
    if(!classic_) {
        out<<"\nDaily life\n"<<writing_->evidence(events_)<<"\n";
        const Event *food=nullptr,*drink=nullptr;
        Tick restMinutes=0; int unfinished=0;
        for(const auto& event:events_) {
            if(event.kind==Kind::Rested) restMinutes+=event.detail;
            if(event.kind==Kind::Interrupted && event.detail!=1) ++unfinished;
            if(event.kind==Kind::MealBite) food=&event;
            if(event.kind==Kind::Completed) {
                if((tableMeal(event.action) && event.detail!=1) || event.action==A::Soup) food=&event;
                if(drinkAction(event.action)) drink=&event;
            }
            if(event.kind==Kind::Treated && event.detail==int(Aid::Water)) drink=&event;
            if(event.kind==Kind::Treated && event.detail==int(Aid::Food)) food=&event;
        }
        if(food) out<<"I last found food recorded at "<<timestamp(food->tick,minuteSteps())<<". ";
        if(drink) out<<"I last found a drink recorded at "<<timestamp(drink->tick,minuteSteps())<<". ";
        if(restMinutes) out<<"The recorded rest periods total "<<restMinutes/60<<" h "<<restMinutes%60<<" min. ";
        if(unfinished) out<<unfinished<<(unfinished==1 ? " accepted activity ended" : " accepted activities ended")<<" before completion. ";
        out<<"\n\nProperty and work\n"<<propertySummary()<<"\n";
    }
    if(expanded_) out<<"\nObservations\n"<<writingReport()<<"\n";
    if(choreography_) writeCareReport(out);
    if(progressive_) writeProgress(out);
    out<<"\nCompleted care\n";
    std::array<int,static_cast<int>(A::Count)> totals{};
    for(const auto& e:events_) if(e.kind==Kind::Completed) ++totals[static_cast<unsigned>(e.action)];
    bool any=false;
    for(unsigned i=0;i<totals.size();++i) if(totals[i] && static_cast<A>(i)!=A::Medical) {
        const Event completed{0,Kind::Completed,static_cast<A>(i),0,choreography_ && tableMeal(A(i)) ? 1 : 0};
        out<<eventText(completed)<<" ("<<totals[i]<<")\n"; any=true;
    }
    if(!any) out<<"No completed care recorded.\n";
    out<<"\nSignificant events\n";
    any=false;
    for(const auto& e:events_) {
        switch(e.kind) {
            case Kind::MildOnset: case Kind::SevereOnset: case Kind::Stabilized: case Kind::Recovered:
            case Kind::Called: case Kind::Arrived: case Kind::Assessed: case Kind::Treated: case Kind::Departed:
            case Kind::ShiftArrival: case Kind::ShiftDeparture: case Kind::ShiftReturn: case Kind::ShiftQuality: case Kind::ShiftStopped: case Kind::WorkDeath: case Kind::TransitDeath: case Kind::AwakeRest: case Kind::RoutineDone: case Kind::RoutinePaused: case Kind::TierUnlocked: case Kind::SupplyBought: case Kind::CellImproved:
            case Kind::DeadlineNotice: case Kind::ExecutionScheduled: case Kind::Executed: case Kind::EscapeReturned:
            case Kind::EscapeDecision: case Kind::Withdrew: case Kind::EscapeBid: case Kind::Escaped: case Kind::Extension: case Kind::OfficerDied: case Kind::PoliceForce: case Kind::EscapeDeath:
            case Kind::VisitInterrupted: case Kind::Released: case Kind::Died:
                out<<timestamp(e.tick,minuteSteps())<<"  -  "<<eventText(e)<<"\n"; any=true; break;
            default: break;
        }
    }
    if(!any) out<<"No significant events recorded.\n";
    return out.str();
}
void Game::save(const std::filesystem::path& path) const {
    const auto staging=std::filesystem::path(path).concat(".tmp");
    std::ofstream file(staging,std::ios::binary|std::ios::trunc);
    if(!file) throw std::runtime_error("Could not open the save file for writing.");
    file<<(tradeTable_ ? "WINDOW-DIARY 29\n" : atlas_.board.enabled ? "WINDOW-DIARY 28\n" : atlas_.scheduledClinic ? "WINDOW-DIARY 27\n" : atlas_.enabled ? "WINDOW-DIARY 26\n" : operations_ ? "WINDOW-DIARY 25\n" : community_ ? "WINDOW-DIARY 11\n" : communal_ ? "WINDOW-DIARY 10\n" :
        enterprise_ ? "WINDOW-DIARY 9\n" : balanced_ ? "WINDOW-DIARY 8\n" : renovations_ ? "WINDOW-DIARY 7\n" : "WINDOW-DIARY 6\n");
    file<<classic_<<' '<<packed_<<' '<<(community_ ? initialDeathSentence_ : deathSentence_)<<' '
        <<expanded_<<' '<<choreography_<<' '<<progressive_<<' '<<initialLevel_;
    if(operations_) file<<' '<<dailyFormLimits_;
    file<<'\n'<<seed_<<' '<<initialDays_<<' '<<tick_<<' '<<static_cast<int>(phase_)<<' '<<input_.size()<<'\n';
    for(const auto& input:input_) {file<<input.tick<<' '<<(input.command ? "input" : info(input.action).id)<<' '<<input.command<<' '<<input.argument;
        if(input.command==36) file<<' '<<input.payload;
        file<<'\n';
    }
    if(community_) file<<"CHECK "<<digest()<<'\n';
    file.close();
    if(!file) throw std::runtime_error("Could not write the complete save file.");
    std::filesystem::rename(staging,path);
}
SaveInfo Game::inspectSave(const std::filesystem::path& path) {
    std::ifstream file(path);
    std::string title;
    if(!std::getline(file,title) || !title.starts_with("WINDOW-DIARY "))
        throw std::runtime_error("Unreadable save");
    const auto versionText=title.substr(13);
    if(versionText.empty() || versionText.size()>2 ||
       versionText.find_first_not_of("0123456789")!=std::string::npos)
        throw std::runtime_error("Unknown save version");
    const int version=std::stoi(versionText);
    if(version<1 || version>29) throw std::runtime_error("Unknown save version");
    bool classic=version==1;
    if(version>=2) {
        std::string options;
        std::getline(file,options);
        std::istringstream fields(options);
        if(!(fields>>classic)) throw std::runtime_error("Incomplete save");
    }
    unsigned seed{};
    int days{}, phase{};
    Tick tick{};
    std::size_t count{};
    if(!(file>>seed>>days>>tick>>phase>>count) || !validDays(days) || tick<0 ||
        tick>2000000000LL || phase<0 || phase>int(Phase::Executed))
        throw std::runtime_error("Invalid save");
    const Tick minutes=480+tick/(classic ? 5 : 20);
    return {phase,days,int(minutes/1440)+1,int((minutes%1440)/60),int(minutes%60)};
}

Game Game::load(std::shared_ptr<const Writing> writing,const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary);
    std::string signature;
    std::getline(file,signature);
    unsigned seed{}; int days{}, phase{};
    Tick tick{}; std::size_t count{};
    const bool version29=signature=="WINDOW-DIARY 29";
    const bool version28=version29 || signature=="WINDOW-DIARY 28";
    const bool version27=version28 || signature=="WINDOW-DIARY 27";
    const bool version26=version27 || signature=="WINDOW-DIARY 26";
    const bool version25=version26 || signature=="WINDOW-DIARY 25";
    const bool version24=version25 || signature=="WINDOW-DIARY 24";
    const bool version23=version24 || signature=="WINDOW-DIARY 23";
    const bool version21=version23 || signature=="WINDOW-DIARY 22" || signature=="WINDOW-DIARY 21";
    const bool version20=version21 || signature=="WINDOW-DIARY 20";
    const bool version19=version20 || signature=="WINDOW-DIARY 19";
    const bool version18=version19 || signature=="WINDOW-DIARY 18";
    const bool version17=version18 || signature=="WINDOW-DIARY 17";
    const bool version16=version17 || signature=="WINDOW-DIARY 16";
    const bool version15=version16 || signature=="WINDOW-DIARY 15";
    const bool version14=version15 || signature=="WINDOW-DIARY 14";
    const bool version13=version14 || signature=="WINDOW-DIARY 13";
    const bool version12=version13 || signature=="WINDOW-DIARY 12";
    const bool version11=version12 || signature=="WINDOW-DIARY 11";
    const bool version10=version11 || signature=="WINDOW-DIARY 10";
    const bool version9=version10 || signature=="WINDOW-DIARY 9";
    const bool version8=version9 || signature=="WINDOW-DIARY 8";
    const bool version7=version8 || signature=="WINDOW-DIARY 7";
    const bool version6=version7 || signature=="WINDOW-DIARY 6";
    const bool version5=version6 || signature=="WINDOW-DIARY 5";
    bool progressive=false; int initialLevel=0;
    const bool version4=version5 || signature=="WINDOW-DIARY 4";
    const bool version3=version4 || signature=="WINDOW-DIARY 3";
    bool expanded=false,choreography=false;
    const bool extended=version3 || signature=="WINDOW-DIARY 2";
    bool capital=false;
    bool classic=true; unsigned packed=0;
    if(extended && !(file>>classic>>packed)) throw std::runtime_error("Invalid property record.");
    if(version3 && (!(file>>capital) || (capital && classic))) throw std::runtime_error("Invalid sentence type.");
    if(version4 && (!(file>>expanded) || (expanded && classic))) throw std::runtime_error("Invalid simulation rules.");
    if(version5 && (!(file>>choreography) || (choreography && !expanded))) throw std::runtime_error("Invalid care simulation.");
    if(version6 && (!(file>>progressive>>initialLevel) || initialLevel<0 || initialLevel>4 || (progressive && !choreography) || (version7 && !progressive))) throw std::runtime_error("Invalid progression state.");
    bool demandBasedRegistration=version13;
    if(version14 && !(file>>demandBasedRegistration)) throw std::runtime_error("Invalid registration rules.");
    if((!extended && signature!="WINDOW-DIARY 1") || !(file>>seed>>days>>tick>>phase>>count) || !validDays(days) ||
        tick<0 || tick>(extended ? 2000000000LL : dayLimit(days)) || phase<0 || phase>(version3 ? 5 : extended ? 4 : 3) || count>std::filesystem::file_size(path)/4 ||
        (phase==0 && (tick!=0 || count!=0)))
        throw std::runtime_error("The save file has an invalid header.");
    Game game(std::move(writing),seed,days,classic,expanded,choreography,progressive,initialLevel,version7,version8,version9,version10,version11,version12,demandBasedRegistration);
    game.setProperty(packed); game.setDeathSentence(capital);
    if(phase) game.begin();
    Tick last=0;
    for(std::size_t i=0;i<count;++i) {
        Tick at{}; std::string id;
        if(!(file>>at>>id) || at<last || at>tick) throw std::runtime_error("The save has an invalid action time.");
        const auto a=std::find_if(actions.begin(),actions.end(),[&](const auto& item){return item.id==id;});
        int command=0, argument=0;
        if(extended && (!(file>>command>>argument) || command<0 || command>(version28 ? 40 : version26 ? 39 : version25 ? 38 : version21 ? 37 : version20 ? 36 : version19 ? 35 : version18 ? 34 : version17 ? 33 : version16 ? 32 : version15 ? 31 : version14 ? 29 : version12 ? 23 : version11 ? 21 : version10 ? 19 : version9 ? 14 : version7 ? 8 : version6 ? 7 : 6))) throw std::runtime_error("Invalid saved command.");
        if(!command && a==actions.end()) throw std::runtime_error("The save has an unknown action.");
        game.advance(at-last);
        if(game.phase()!=Phase::Playing) throw std::runtime_error("The save has actions after its ending.");
        if(command==1) game.workChoice(argument);
        else if(command==2) game.buy(argument);
        else if(command==3) game.stopActivity();
        else if(command==4) game.attemptEscape(argument);
        else if(command==5) game.switchRoom(argument);
        else if(command==6) game.decideEscape(argument);
        else if(command==7) game.buySupply(argument);
        else if(command==8) game.installUpgrade(argument);
        else if(command==9) game.visitShop(argument!=0);
        else if(command==10) game.buyTradeItem(argument);
        else if(command==11) game.buyLicence(argument);
        else if(command==12) game.acquireQuota(argument);
        else if(command==13) game.beginTheft(argument);
        else if(command==14) game.chooseTheft(argument);
        else if(command==15) game.visitPublic(PublicPlace(argument));
        else if(command==16) game.bookWork(argument);
        else if(command==17 && argument>=0) game.choosePublicFood(argument%64,argument/64);
        else if(command==18 && argument>=0) game.interactPublic(argument%64,argument/64);
        else if(command==19) game.reportIncident();
        else if(command==20 && argument>=0)
            game.interact(CommunityAction(argument/(32768*64)),argument%64,(argument/64)%32768);
        else if(command==21 && argument>=0)
            game.developer(DevAction(argument/(20001*64)),(argument/20001)%64,argument%20001-10000);
        else if(command==22 && argument>=0) game.applyForWork(argument/4,ApplyMode(argument%4));
        else if(command==23 && argument>=0) game.homeAction(HomeAction(argument/65536),argument%65536);
        else if(command==24 && argument>=0) game.enqueueActivity(ActivityOrder::decode(argument));
        else if(command==25 && argument>0) game.removeQueuedActivity(unsigned(argument));
        else if(command==26 && argument==0) game.enableRefinedServices();
        else if(command==27 && argument>=0 && argument<262144)
            game.collectTray({(argument&63)-1,((argument>>6)&63)-1,((argument>>12)&63)-1});
        else if(command==28) game.chooseDiningTable(argument);
        else if(command==29 && argument==0) game.refuseWorkCall();
        else if(command==30 && argument==0) game.enableRegistrationRounds();
        else if(command==31 && (argument==0 || argument==1)) game.finishRegistrationVisit(argument==1);
        else if(command==32) game.encounter(argument);
        else if(command==33) game.planAction(argument);
        else if(command==34) game.fieldAction(argument);
        else if(command==35) game.exchangeDeal(argument);
        else if(command==36) {
            std::string terms;std::getline(file,terms);
            game.proposeTrade(argument,TradeBasket::decode(terms));
        }
        else if(command==37 && (argument!=-2 || version23)) game.socialAction(argument);
        else if(command==38) game.storageAction(argument);
        else if(command==39) game.mapAction(argument);
        else if(command==40) game.operationAction(argument);
        else if(command!=0) throw std::runtime_error("Invalid saved command argument.");
        else game.request(static_cast<A>(a-actions.begin()));
        if(game.input().size()!=i+1) throw std::runtime_error("A saved command was invalid at this point in the sentence.");
        last=at;
    }
    game.advance(tick-last);
    if(version11) {
        std::string marker;
        std::uint64_t checksum{};
        if(!(file>>marker>>checksum) || marker!="CHECK" || checksum!=game.digest())
            throw std::runtime_error("The saved session failed its integrity check.");
    }
    std::string extra;
    if((file>>extra) || static_cast<int>(game.phase())!=phase || game.tick()!=tick)
        throw std::runtime_error("The save timeline could not be reproduced.");
    game.previous_=game.view_;
    return game;
}
std::uint64_t Game::digest() const {
    std::uint64_t hash=0xcbf29ce484222325ull;
    auto add=[&](std::uint64_t value){hash=(hash^value)*0x100000001b3ull;};
    if(atlas_.enabled) {
        const auto& m=atlas_;
        add(26);add(m.outside);add(m.alarm);add(m.violent);add(m.objective);add(m.deployed.to_ullong());add(m.monitored.to_ullong());
        for(int n:{m.floor,m.room,m.origin,m.keys,m.vx,m.vy,m.breath,m.operation,m.security,m.revision,m.lastCheck,
            m.watcher,m.haulCredits,m.haulValue,m.lastWork,m.chatTurns,m.pendingRoom,m.position.x,m.position.y,m.previous.x,m.previous.y}) add(n);
        for(auto n:{m.pursuitAt,m.safeUntil,m.summonAt,m.nextTurn,m.useAt,m.invitedAt,m.tunnelAt,m.entryAt,m.surrenderAt}) add(n);
        add(m.lastInvited);
        const auto feed=[&](const MapFeed& f) {
            add(int(f.action));add(f.start);add(f.until);add(f.subject);add(f.generation);add(f.serial);
            for(char c:f.name) add(c);
        };
        feed(m.eliFeed);
        add(m.excursion.room);add(m.excursion.ends);for(int n:m.excursion.participants) add(n);
        for(int n:m.haul) add(n);
        for(const auto& a:m.actors) {
            for(int n:{a.position.x,a.position.y,a.previous.x,a.previous.y,a.floor,a.generation,a.node,a.toward,a.destination,a.room,a.justLeft,a.entering,a.breath,a.cargo,a.cargoCredits}) add(n);
            add(a.reactsAt);add(a.turnAt);add(a.entryAt);add(a.pursuitUntil);add(a.outside);add(a.searching);add(a.running);
            feed(a.feed);
        }
        for(const auto& r:m.rooms) {add(r.stock);add(r.takeCount);add(r.unlocked);add(r.underConstruction);}
        for(const auto& f:m.floors) for(auto tile:f.chart) add(tile);
        for(const auto& f:m.finds) {add(f.position.x);add(f.position.y);add(f.floor);add(f.day);add(f.item);add(f.gone);}
        for(const auto& n:m.notes) {add(n.generation);add(n.topic);add(n.day);}
        if(m.scheduledClinic) {
            add(27);add(m.revised);
            if(m.revised) {
                add(m.incidentFloor);add(m.incidentKind);add(m.incidentUntil);add(m.slowedUntil);
                for(const auto& floor:m.floors) {
                    add(floor.width);add(floor.height);add(floor.chartRevision);
                    for(const auto& node:floor.nodes) {
                        add(node.position.x);add(node.position.y);
                        for(int link:node.links) add(link);
                    }
                    for(const auto& route:floor.shortcuts) add(route.open);
                    for(const auto& door:floor.chartDoors) {add(door.room);add(door.position.x);add(door.position.y);}
                }
                for(const auto& r:m.rooms) {add(int(r.kind));add(r.floor);add(r.door.x);add(r.door.y);}
                for(const auto& trap:m.traps) {add(trap.floor);add(int(trap.kind));add(trap.position.x);add(trap.position.y);add(trap.readyAt);}
            }
        }
    }
    if(atlas_.board.enabled) {
        const auto& op=atlas_.board;
        add(28);add(op.loot);add(op.loud);add(op.workCover);add(op.cameraOverride);add(op.leftWorkCover);add(int(op.stage));
        add(op.target);add(op.eliSneakDay);add(op.peek);add(op.cctvUntil);add(op.lockdownUntil);add(op.whistleUntil);add(op.leaderRevisits);
        for(int i:op.required) add(i);
        for(int i:op.shares) add(i);
        for(int i:op.cellKit) add(i);
        for(const auto& member:op.members) {
            add(member.generation);add(member.sneakDay);add(member.frustration);add(member.attending);add(member.bonus);add(member.heardCall);add(member.sharesKnowledge);
            const auto& order=member.order;
            add(int(order.status));add(order.task);add(order.target);add(order.serial);add(order.contactAt);add(order.finishAt);
            for(const auto& item:member.locker) {add(item.id);add(item.condition);}
            for(int room:member.routes) add(room);
        }
        for(const auto& item:op.heldGoods) {add(item.id);add(item.condition);}
        for(const auto& shipment:op.shipments) {
            add(shipment.recipient);add(shipment.generation);add(shipment.item.id);add(shipment.item.condition);add(shipment.due);
        }
    }
    if(field_.clock.enabled) {
        const auto& d=field_.clock;add(22);add(d.offence);add(d.reported);add(d.direction);add(d.previous);add(d.renovatedDay);add(d.strikeAt);add(d.opponentAt);
        for(int n:d.edition) add(n);
        for(auto& row:d.changes) for(int n:row) add(n);
        for(auto& person:d.walkers) for(auto& walk:person) {add(walk.generation);add(walk.cell);for(int n:walk.notes) add(n);}
    }
    if(field_.clock.motion.enabled) {
        const auto& m=field_.clock.motion;
        add(24);add(m.keys);add(m.endurance);add(m.recovery);add(m.nextHazard);add(m.restUntil);
        auto body=[&](const GalleryBody& b) {
            for(int n:{b.x,b.y,b.previousX,b.previousY,b.vx,b.vy,b.breath,b.waypoint}) add(n);
            add(b.running);add(b.winded);
            for(int n:b.pack.rations) add(n);
            for(int n:b.pack.finds) add(n);
            for(int n:b.pack.tools) add(n);
            for(const auto& stack:b.pack.condition.pieces) {add(stack.size());for(int n:stack) add(n);}
        };
        for(int n:m.plannedFood) add(n);
        for(int n:m.plannedTools) add(n);
        for(int n:m.conditioning) add(n);
        body(m.eli);for(const auto& crew:m.crew) body(crew);
    }
    if(storageEnabled()) {
        add(25);add(storage_.activeAssignment);add(storage_.fittingOrders.to_ulong());add(storage_.gymOrders);
        for(int n:storage_.capacityTier) add(n);
        for(int n:storage_.capacityOrders) add(n);
        for(int n:storage_.residentOrders) add(n);
        for(int n:storage_.residentFittings) add(n);
        for(const auto& place:{&storage_.carry,&storage_.shared}) {
            add(place->size());
            for(const auto& unit:*place) {add(unit.id);add(unit.condition);}
        }
    }
    if(socialLife_.occasionalBids) add(23);
    if(socialLife_.enabled) {
        const auto& s=socialLife_;add(21);add(s.caller);add(s.callerGeneration);add(s.requested);add(s.chatActor);add(s.topic);
        add(int(s.place));add(int(s.stage));add(s.approached);add(s.nextOffer);add(s.returnAt);add(s.returnActor);add(int(s.returnPlace));
        for(auto c:s.opening) add(c);
        for(auto c:s.bid.encode()) add(c);
        for(const auto& m:s.memory) {add(m.generation);add(m.pressure);add(m.visits);add(m.quietUntil);add(m.lastReward);for(int day:m.topicDay) add(day);}
    }
    if(tradeTable_) add(29);
    if(trading_) {
        add(trading_);
        auto condition=[&](const FindCondition& stock) {
            for(const auto& pieces:stock.pieces) {add(pieces.size());for(auto grade:pieces) add(grade);}
        };
        condition(field_.carriedCondition);condition(field_.haulCondition);condition(field_.reserveCondition);
        for(const auto& contact:field_.gifts) condition(contact.condition);
    }
    if(field_.enabled) {
        const auto& f=field_;add(f.enabled);add(f.survey);add(f.surveyDraft);add(f.noticed);add(f.payout);add(f.ledgerOpen);add(f.meeting);
        for(int v:{f.revision,f.heat,f.deploymentHeat,f.fund,f.reserveWeight,f.visitDay,f.totalValue,f.kindBefore,f.meetingSite}) add(v);
        add(f.lastCheck);
        for(const auto& map:f.maps) {add(map.width);add(map.height);for(char v:map.floor) add(v);for(auto v:map.chart) add(v);for(auto v:map.pins) add(v);for(auto v:map.spent) add(v);}
        for(auto pair:f.stops) {add(pair[0]);add(pair[1]);}
        for(auto v:f.haul) add(v);
        for(auto v:f.collectibles) add(v);
        for(auto v:f.reserve) add(v);
        for(auto v:f.present) add(v);
        for(const auto& m:f.members) {for(int v:{m.generation,m.briefed,m.weight,m.errand,m.earned,m.tripGeneration,m.lastLedgerDay}) add(v);add(m.invited);add(m.reportAt);for(char c:m.pendingTip) add(c);}
        for(const auto& g:f.gifts) {add(g.generation);for(int v:g.objects) add(v);for(auto v:g.clothes) {add(int(v.state));add(v.soil);}}
        for(const auto& speaker:f.voiceUses) for(unsigned n:speaker) add(n);
        for(char c:f.report) add(c);
        for(char c:f.said) add(c);
    }
    if(plan_.enabled) {
        const auto& p=plan_;add(p.enabled);add(p.live);add(p.loud);add(p.random);add(p.nextPetition);
        for(int v:{p.kind,p.method,p.leader,p.runs,p.width,p.height,p.exit,p.assignedTask}) add(v);
        for(int n:p.shared) add(n);
        for(const auto& m:p.members) {
            for(int n:{m.generation,m.role,m.pendingRole,m.request,m.cell,m.state,m.goal}) add(n);
            add(m.review);for(int n:m.kit) add(n);
        }
        for(char t:p.tiles) add(t);
        for(auto n:p.seen) add(n);
        for(auto n:p.visible) add(n);
    }
    if(encounters_.used) {
        const auto& e=encounters_;
        for(int n:{e.cell,e.turn,e.seals,e.shields,e.duel,e.rivalHP,e.round,e.guardIndex,e.strength,e.charges,e.trainingStation,e.cellEquipment,e.damageDealt,e.trainingPlace}) add(n);
        add(e.trainingStart);add(e.trainingEnd);add(e.lastBeat);add(e.maze);
        for(int i=0;i<(plan_.enabled ? guardCount : 3);++i) {
            const auto& guard=e.guards[i];
            for(int n:{guard.cell,guard.heading,guard.alert,guard.target,guard.waiting,guard.actor}) add(n);
        }
        for(int n:e.trail) add(n);
        for(int n:e.crew) add(n);
        for(int n:e.proven) add(n);
        for(int n:e.gear) add(n);
        for(int n:e.vendorGeneration) add(n);
        for(auto& vendor:e.sold) for(int n:vendor) add(n);
    }
    add(days_); add(escapeRoute_); add(nextEscape_); add(packed_); add(credits_); add(outfit_); add(bladder_); add(bowel_); add(shift_.round); add(shift_.cursor); add(shift_.value);
    for(auto n:inventory_) add(n);
    add(communal_); if(communal_) {
        add(prison_.today.to_ulong()); add(prison_.uncalled.to_ulong()); add(prison_.tomorrow.to_ulong()); add(prison_.rng);
        add(prison_.servedResidents.to_ulong()); add(prison_.mealService); add(prison_.noticeDay); add(prison_.plateBites);
        add(prison_.dietBalance);add(prison_.freshFood);add(prison_.sharedTime);add(prison_.senseOfSafety);
        for(int appetite:prison_.appetite) add(appetite);
        for(int appeal:prison_.dishAppeal) add(appeal);
        for(auto person:prison_.people) {
            add(person.hunger);add(person.thirst);add(person.rest);add(person.mood);add(person.distress);
            add(person.health);add(person.rapport);add(person.penalty);add(person.supplies);add(person.earnings);
        }
        for(auto scene:prison_.exposed) for(auto item:scene) {add(int(item.type));add(item.item);add(item.risk);}
        for(int n:prison_.goods) add(n);
        for(int n:prison_.property) add(n);
        for(int n:prison_.materials) add(n);
        for(int n:prison_.portions) add(n);
        for(int n:prison_.payHeld) add(n);
        add(prison_.wallet); add(prison_.plateEnd); add(int(prison_.place)); add(prison_.freeClaimed);
        add(prison_.queueAhead); add(prison_.queued);add(prison_.mealReady);
        for(int stock:prison_.pantry) add(stock);
        for(int stock:prison_.foodStock) add(stock);
    }
    if(community_) {
        const auto& c=communityState_;
        add(c.rng);add(initialDeathSentence_);add(int(c.cornerOrigin));add(c.cornerGuest);add(c.cornerUntil);
        add(c.arrivals);add(c.releases);add(c.removals);add(c.staffChanges);add(c.nextFundingDay);
        add(c.lastArrival);add(c.lastDeparture);add(c.lastDepartureKind);add(c.lastExchange);
        add(c.invitation.actor);add(c.invitation.reason);add(c.invitation.motive);add(c.invitation.expires);
        add(c.question.actor);add(c.question.topic);add(c.question.expires);
        add(theft_.challenge);add(theft_.rank);add(theft_.source);add(theft_.reveal);add(theft_.lastBeat);
        for(int value:theft_.sequence) add(value);
        for(const auto& person:c.contacts) {
            add(person.onRoster);add(person.personality);add(person.courage);add(person.honesty);add(person.regard);
            add(person.generation);add(person.focus);add(person.energy);add(person.morale);add(person.credits);
            add(person.tenure);add(person.requests);
            for(int n:person.possessions) add(n);
        }
        for(auto check:c.checks) {add(check.actor);add(check.generation);add(check.topic);add(check.guess);add(check.expected);add(check.due);}
        for(auto rival:c.rivals) {add(rival.actor);add(rival.finish);}
    }
    if(operations_) {
        if(dailyFormLimits_) {add(13);add(service_.explicitShower);}
        if(refinedServices()) {
            add(service_.radioWear);add(service_.workOffences);add(service_.formsRestrictedUntil);add(service_.lastWorkOffence);
            add(shift_.canteenStock);add(service_.workCall.job);add(service_.workCall.officer);add(service_.workCall.at);add(service_.workCall.due);add(service_.shiftEscort);
            for(int dish:service_.additionalDishes) add(dish);
            for(int dish:service_.tray.dishes) add(dish);
            add(service_.tray.table);add(service_.tray.lineSince);add(service_.tray.ready);
            add(service_.tray.collected);add(service_.tray.seatedAt);add(service_.tray.served);add(service_.tray.finished);
        }
        if(registrationRounds()) {
            const auto& round=registrationRound();
            add(round.day);add(round.nextCell);add(round.stageSince);add(round.stageEnd);add(int(round.stage));
            add(round.officer);add(round.cell);add(round.rotation);add(round.eliCell);add(round.eliDue);
            add(round.finished);add(round.delivered.to_ulong());
        }
        if(lastQueueId_) {
            add(lastQueueId_);add(actionQueue_.size());
            for(const auto& entry:actionQueue_) {
                add(entry.id);add(entry.order.code());add(int(entry.place));add(entry.visit);add(entry.service);add(entry.day);
            }
        }
        add(service_.rng);add(shift_.showerMaintenance);add(service_.priorityChits);add(service_.payHeld);add(service_.prepMeals);
        add(service_.lastWash);add(service_.lastRubbish);add(service_.pendingGarment);
        add(service_.bladderMinutes);add(service_.wetFloor);add(service_.binAway);
        for(int n:service_.residentHygiene) add(n);
        for(int n:service_.washSupplies) add(n);
        for(int n:service_.shopWash) add(n);
        if(service_.destination>=0) add(service_.destination);
        if(service_.falseCalls) add(service_.falseCalls);
        add(service_.showered.to_ulong());add(service_.showerProduct);add(service_.exitSince);add(service_.escortedExit);
        for(const auto& cloth:service_.wardrobe) {add(int(cloth.state));add(cloth.soil);}
        for(int n:service_.worn) add(n);
        for(int n:service_.shopClothes) add(n);
        for(const auto* group:{&service_.loose,&service_.bin,&service_.floor,&service_.inTransit})
            for(int n:*group) add(n);
        for(const auto& scores:service_.training) for(auto t:scores) {add(t.skill);add(t.experience);}
        for(const auto* desk:{&service_.today,&service_.next}) {
            add(desk->day);add(desk->opensAt);add(desk->closesAt);add(desk->decideAt);add(desk->decided);
            for(int i=0;i<workListingCount();++i) {
                const auto& crew=desk->crews[i];
                add(desk->plan.work[i].start);add(desk->plan.work[i].end);
                add(crew.residents.to_ulong());add(crew.applicants.to_ulong());add(crew.officialBriefing.to_ulong());
                add(crew.eliApplied);add(int(crew.method));
                for(int n:crew.knownApplicationCount) add(n);
                add(crew.seats);add(crew.officer);add(crew.reserved);
                add(crew.eli);add(crew.eliWorked);add(crew.started);add(crew.completed);
            }
        }
        for(int n:service_.residentBins) add(n);
        for(auto n:service_.mealsServedAt) add(n);
        for(int n:service_.ownedNotes) add(n);
        for(int n:service_.borrowedNotes) add(n);
        for(int n:service_.noteDue) add(n);
        for(int n:service_.impressions) add(n);
        for(auto n:service_.discardedVisits) add(n);
        for(const auto& copy:service_.copies) {
            add(copy.actor);add(copy.generation);add(copy.discarded);
            for(unsigned char c:copy.text) add(c);
            for(unsigned char c:copy.patient) add(c);
        }
        add(service_.caught.actor);add(service_.caught.officer);add(service_.caught.since);
    }
    add(enterprise_); if(enterprise_) {
        add(int(marketStage_)); add(marketSince_); add(licences_.to_ulong()); add(shiftsUsed_); add(extraQuotas_);
        add(banUntil_); add(isolationUntil_); add(rationDay_); add(theftUsed_); add(theft_.item); add(theft_.entered); add(theft_.deadline);
        add(crisisMinutes_); add(crisisDeath_);
        for(int count:tradeStock_) add(count);
    }
    add(balanced_); add(renovations_); add(upgrades_.to_ulong());
    add(progressive_); add(progressLevel_); add(variety_);
    for(int stock:supplies_) add(stock);
    add(choreography_); add(int(trayFood_)); add(trayServed_); add(trayBites_); add(hamperShirt_); add(task_.plannedOutfit); add(task_.priorOutfit);
    add(expanded_); add(lastShiftDay_); add(awakeRest_); add(static_cast<unsigned>(shift_.stage)); add(shift_.stageSince);
    add(int(visit_.worksite)); add(shift_.waitingForDoctor);
    if(visit_.clinic!=ClinicCare::None) add(int(visit_.clinic));
    if(visit_.emergency) add(1);
    for(const auto& record:medicalRecords_) if(record.clinic!=ClinicCare::None) add(int(record.clinic));
    for(bool setting:roomSettings_) add(setting);
    for(auto count:needVoiceCount_) add(count);
    add(deathSentence_); add(escapeDecision_); add(escapeStarted_); add(freeMeals_); add(fluid_); add(foodTransit_);
    add(shift_.pattern); add(shift_.errors); add(shift_.step); add(shift_.target); add(task_.duration);
    add(seed_); add(rng_); add(tick_); add(health_); add(illness_); add(mood_); add(shaken_);
    add(window_); add(radio_); add(lamp_); add(blanket_); add(task_.elapsed); add(task_.next);
    add(static_cast<unsigned>(phase_)); add(static_cast<unsigned>(visit_.stage)); add(visit_.elapsed);
    add(static_cast<unsigned>(ending_.death)); add(visit_.benefit);
    for(int value:needs_) add(value);
    for(const auto& l:recent_) for(unsigned char c:l) add(c);
    for(const auto& e:events_) {
        add(e.tick); add(static_cast<unsigned>(e.kind)); add(static_cast<unsigned>(e.action)); add(e.request); add(e.detail);
        for(unsigned char c:e.participant) add(c);
        for(unsigned char c:e.note) add(c);
    }
    return hash;
}
}
