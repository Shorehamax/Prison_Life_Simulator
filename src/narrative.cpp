#include "sim.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <set>
#include <map>
namespace wd {
namespace {
std::vector<std::vector<std::string>> rows(const std::filesystem::path& path,int columns) {
    std::ifstream file(path);
    if(!file) throw std::runtime_error("Missing writing table: "+path.string());
    std::vector<std::vector<std::string>> result;
    for(std::string line;std::getline(file,line);) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        if(line.empty() || line[0]=='#') continue;
        std::istringstream split(line); std::vector<std::string> parts;
        for(std::string part;std::getline(split,part,'|');) {
            if(part.empty() || part.find_first_of("{}")!=part.npos) throw std::runtime_error("Invalid writing fragment.");
            parts.push_back(part);
        }
        if(int(parts.size())!=columns) throw std::runtime_error("Incorrect column count in "+path.string());
        result.push_back(std::move(parts));
    }
    return result;
}
}
void Writing::loadTables(const std::filesystem::path& directory) {
    const auto needs=rows(directory/"needs.txt",7), reports=rows(directory/"assessment.txt",5);
    if(needs.size()!=needPhrases.size() || reports.size()!=assessments.size()) throw std::runtime_error("Incomplete writing tables.");
    std::set<std::string> names;
    for(unsigned n=0;n<needs.size();++n) {
        if(needKey(n)!=needs[n][0] || !names.insert(needs[n][0]).second) throw std::runtime_error("Incorrect need key in writing table.");
        std::copy(needs[n].begin()+1,needs[n].end(),needPhrases[n].begin());
    }
    const auto voices=rows(directory/"voices-life.txt",13), notes=rows(directory/"observations.txt",5);
    if(voices.size()!=needVoices.size() || notes.size()!=observations.size()) throw std::runtime_error("Incomplete expanded writing.");
    std::set<std::string> voiceLines;
    for(unsigned n=0;n<voices.size();++n) {
        if(voices[n][0]!=needKey(n)) throw std::runtime_error("Expanded voice rows are out of order.");
        for(unsigned i=0;i<needVoices[n].size();++i) {
            needVoices[n][i]=voices[n][i+1];
            if(!voiceLines.insert(needVoices[n][i]).second) throw std::runtime_error("Repeated expanded voice line.");
        }
    }
    constexpr std::array keys{"stopped","no_shift","shift","visit","work_call","awake","urine","stool","dry","switches"};
    for(unsigned i=0;i<notes.size();++i) {
        if(notes[i][0]!=keys[i]) throw std::runtime_error("Observation rows are out of order.");
        std::copy(notes[i].begin()+1,notes[i].end(),observations[i].begin());
    }
    const auto care=rows(directory/"care-notes.txt",5);
    constexpr std::array careKeys{"dining","untouched","partial","full","tap","rinse","towel","seat",
        "empty","urine","stool","flush","fetch","changed","hamper","hands","hands_dry"};
    if(care.size()!=careKeys.size()) throw std::runtime_error("Incomplete care notes.");
    std::set<std::string> distinctCare;
    for(unsigned i=0;i<care.size();++i) {
        if(care[i][0]!=careKeys[i]) throw std::runtime_error("Care note rows are out of order.");
        for(unsigned variant=0;variant<4;++variant) {
            careNotes[i][variant]=care[i][variant+1];
            if(!distinctCare.insert(careNotes[i][variant]).second) throw std::runtime_error("Repeated care note.");
        }
    }
    for(const auto& row:rows(directory/"ambience.txt",6)) {
        if(!ambient.emplace(row[0],std::vector<std::string>(row.begin()+1,row.end())).second)
            throw std::runtime_error("Duplicate atmosphere label.");
    }
    const auto extra=rows(directory/"voices-more.txt",13);
    if(extra.size()!=extraNeedVoices.size()) throw std::runtime_error("Incomplete additional need dialogue.");
    for(unsigned n=0;n<extra.size();++n) {
        if(extra[n][0]!=needKey(n)) throw std::runtime_error("Additional need voices are out of order.");
        for(unsigned i=0;i<extraNeedVoices[n].size();++i) {
            extraNeedVoices[n][i]=extra[n][i+1];
            if(!voiceLines.insert(extraNeedVoices[n][i]).second) throw std::runtime_error("Repeated additional need line.");
        }
    }
    ambientExpanded=ambient;
    for(const auto& row:rows(directory/"ambience-more.txt",6)) {
        auto& lines=ambientExpanded[row[0]];
        lines.insert(lines.end(),row.begin()+1,row.end());
    }
    for(auto key:{"topper","mat","writing_station","warm_shower","wall_phone"})
        if(!ambientExpanded.contains(key)) throw std::runtime_error("Missing room fitting description.");
    for(const auto& row:rows(directory/"casebook.txt",6)) {
        if(!casebook.emplace(row[0],std::vector<std::string>(row.begin()+1,row.end())).second)
            throw std::runtime_error("Duplicate casebook topic.");
    }
    for(auto key:{"bed","desk","exercise","wash","other","stopped","purchased","fittings","access","shifts","supplies","calls","rain","overcast","clear"})
        if(!casebook.contains(key)) throw std::runtime_error("Missing casebook topic.");
    constexpr std::array measures{"health","illness","hydration","food","sleep","warmth","stamina","air","bladder","bowels"};
    constexpr std::array bands{"good","watch","low","urgent"};
    const auto medical=rows(directory/"medical-notes.txt",2+medicalVariants);
    if(medical.size()!=medicalMeasureCount*medicalGrades) throw std::runtime_error("Incomplete health report notes.");
    std::set<std::string> distinctMedical;
    for(unsigned m=0;m<measures.size();++m) for(unsigned g=0;g<bands.size();++g) {
        const auto& row=medical[m*medicalGrades+g];
        if(row[0]!=measures[m] || row[1]!=bands[g]) throw std::runtime_error("Health report notes are out of order.");
        for(unsigned v=0;v<medicalVariants;++v) {
            medicalNotes[m][g][v]=row[v+2];
            if(!distinctMedical.insert(row[v+2]).second) throw std::runtime_error("Repeated health report note.");
        }
    }
    const auto work=rows(directory/"workshop-notes.txt",6);
    constexpr std::array settlements{"unpaid","partial","corrected","complete"};
    if(work.size()!=2*jobs.size()+settlements.size()) throw std::runtime_error("Incomplete workshop writing.");
    for(unsigned i=0;i<jobs.size();++i) for(int night=0;night<2;++night) {
        const auto& row=work[i*2+night];
        if(row[0]!=info(jobs[i]).id || row[1]!=(night ? "night" : "day"))
            throw std::runtime_error("Workshop captions are out of order.");
        workshopNotes[i][night].assign(row.begin()+2,row.end());
    }
    for(unsigned i=0;i<settlements.size();++i) {
        const auto& row=work[2*jobs.size()+i];
        if(row[0]!=settlements[i] || row[1]!="pay") throw std::runtime_error("Payroll notes are out of order.");
        workPayNotes[i].assign(row.begin()+2,row.end());
    }
    for(const auto& row:rows(directory/"enterprise.txt",7)) {
        if(!enterpriseWords.emplace(row[0],std::vector<std::string>(row.begin()+1,row.end())).second)
            throw std::runtime_error("Duplicate new writing topic.");
    }
    for(const auto& row:rows(directory/"community.txt",7)) {
        if(!communityWords.emplace(row[0],std::vector<std::string>(row.begin()+1,row.end())).second)
            throw std::runtime_error("Duplicate community writing topic.");
    }
    for(const auto& row:rows(directory/"services.txt",7)) {
        if(!serviceWords.emplace(row[0],std::vector<std::string>(row.begin()+1,row.end())).second)
            throw std::runtime_error("Duplicate services writing topic.");
    }
    const auto premium=rows(directory/"specialist-notes.txt",6);
    if(premium.size()!=2*premiumJobs.size()) throw std::runtime_error("Incomplete specialist writing.");
    for(unsigned i=0;i<premiumJobs.size();++i) for(int night=0;night<2;++night) {
        const auto& row=premium[i*2+night];
        if(row[0]!=info(premiumJobs[i]).id || row[1]!=(night ? "night" : "day"))
            throw std::runtime_error("Specialist captions are out of order.");
        workshopNotes[i+jobs.size()][night].assign(row.begin()+2,row.end());
    }
    for(auto key:{"happy","happy2","happy3","happy4","happy5","low","low2","low3","low4","low5","crisis","crisis2","crisis3","crisis4","crisis5","theft_good","theft_bad","schedule","fitting","return",
        "doctor_open","doctor_crisis","doctor_execution","doctor_incident","doctor_injury","doctor_compound","doctor_illness",
        "doctor_decline","doctor_evidence","doctor_no_visit","doctor_followup","doctor_crisis_followup","notice_open","notice_shop","notice_closed","notice_common","notice_inside","notice_dispatch",
        "notice_intake","notice_no_meals","diet_repeated","diet_welcome","emergency_fire","emergency_riot","emergency_building",
        "sport","social_warm","social_neutral","peer_took","peer_hurt","peer_abuse","peer_theft","need_fresh","need_company","need_safety"})
        if(!enterpriseWords.contains(key)) throw std::runtime_error("Incomplete new writing topics.");
    for(auto line:rows(directory/"context.txt",1)) contexts.push_back(line[0]);
    if(contexts.size()!=14) throw std::runtime_error("Incomplete contextual speech table.");
    constexpr const char* domains[]={"meals","drinks","rest","care","contact"};
    for(unsigned i=0;i<reports.size();++i) {
        if(reports[i][0]!=domains[i]) throw std::runtime_error("Unknown report domain.");
        std::copy(reports[i].begin()+1,reports[i].end(),assessments[i].begin());
    }
}
std::string Writing::needSpeech(int n,int grade,int context,int ask) const {
    const auto& words=needPhrases.at(n);
    return words.at(grade)+" "+words.at(4+ask)+" "+contexts.at(context);
}
void Game::contextualNeed(int n) {
    const int grade=std::clamp(3-needs_[n]/2000,0,3);
    const int hour=(480+tick_/minuteSteps())/60%24;
    std::vector<int> contexts{hour<5 ? 4 : hour<11 ? 0 : hour<16 ? 1 : hour<20 ? 2 : 3};
    const bool inRoom=shift_.job==Action::Count && escapeRoute_<0;
    if(inRoom && radio_) contexts.push_back(5);
    if(inRoom && window_) contexts.push_back(6);
    if(inRoom && lamp_) contexts.push_back(7);
    if(std::any_of(events_.rbegin(),events_.rend(),[](auto& e){return e.kind==Kind::ShiftPay;})) contexts.push_back(8);
    if(visitsCompleted_ && visit_.stage==Stage::Idle) contexts.push_back(9);
    if(packed_) contexts.push_back(10);
    const auto remaining=sentenceSteps()-tick_;
    if(deathSentence_) {
        contexts.push_back(12);
        if(remaining<60*minuteSteps()) contexts.push_back(13);
    } else if(remaining<240*minuteSteps()) contexts.push_back(11);
    int context{}, ask{}; std::string id;
    for(unsigned i=0;i<8;++i) {
        context=contexts[random(static_cast<unsigned>(contexts.size()))]; ask=random(2);
        const auto key="need"+std::to_string(n)+"_";
        id=key+std::to_string(grade)+"+"+key+std::to_string(4+ask)+"+context"+std::to_string(context);
        if(std::find(recent_.begin(),recent_.end(),id)==recent_.end()) break;
    }
    auto words=writing_->needSpeech(n,grade,context,ask);
    subtitle_={id,"Eli",words,tick_+std::max<Tick>(150,words.size()*2)};
    remember(id);
}
void Game::giveNeedVoice(int n) {
    const int level=needs_[n]<2550 ? 2 : needs_[n]<5100 ? 1 : 0;
    auto& last=voiceLastUsed_[n];
    const unsigned pool=renovations_ ? 24 : 12;
    const unsigned start=(seed_*31u+unsigned(n)*13u+needVoiceCount_[n]*7u)%pool;
    int chosen=-1;
    unsigned oldest=0;
    // Prefer fitting lines that haven't been heard, then the least recently used.
    for(unsigned offset=0;offset<pool;++offset) {
        const unsigned i=(start+offset)%pool;
        const int distance=std::abs(int((i%12)/4)-level);
        if(distance>(renovations_ ? 0 : 1)) continue;
        const unsigned rank=last[i]*2u+unsigned(distance!=0);
        if(chosen<0 || rank<oldest) {chosen=int(i);oldest=rank;}
    }
    last[chosen]=++needVoiceCount_[n];
    const auto& words=chosen<12 ? writing_->needVoices[n][chosen] : writing_->extraNeedVoices[n][chosen-12];
    const auto key="life"+std::to_string(n)+"_"+std::to_string(chosen);
    subtitle_={key,"Eli",words,tick_+std::max<Tick>(145,words.size()*2)};
    remember(key);
}
std::string Game::writingReport() const {
    std::array<unsigned,10> totals{};
    std::array<Tick,10> latest{};
    for(const auto& event:events_) {
        auto mark=[&](int fact){++totals[fact];latest[fact]=event.tick;};
        if(event.kind==Kind::ShiftStopped) mark(0);
        if(event.kind==Kind::ShiftArrival) mark(2);
        if(event.kind==Kind::Arrived) mark(3);
        if(event.kind==Kind::Called && event.detail) mark(4);
        if(event.kind==Kind::AwakeRest) mark(5);
        if(event.kind==Kind::ToiletResult) {
            if(event.detail&1) mark(6);
            if(event.detail&2) mark(7);
            if(!event.detail) mark(8);
        }
        if(event.kind==Kind::Completed && isSwitchAction(event.action)) mark(9);
    }
    totals[1]=totals[2]==0;
    std::ostringstream text;
    constexpr const char* records[]={"Early shift stops","", "Workshop arrivals","Medical arrivals","Workplace calls",
        "Awake rests","Urine recorded","Stool recorded","Visits with no output","Room adjustments"};
    for(unsigned i=0;i<totals.size();++i) if(totals[i]) {
        const auto variation=(seed_+i*17+totals[i]*7+latest[i])%4;
        text<<writing_->observations[i][variation];
        if(i!=1) text<<" "<<records[i]<<": "<<totals[i]<<". Last recorded "<<timestamp(latest[i],minuteSteps())<<".";
        text<<'\n';
    }
    if(renovations_) writeCaseNotes(text);
    return text.str();
}
void Game::writeCaseNotes(std::ostream& text) const {
    enum Topic {Bed,Desk,Exercise,Wash,Other,Stopped,Purchased,Fittings,Access,Shifts,Supplies,Calls};
    constexpr std::array keys{"bed","desk","exercise","wash","other","stopped","purchased","fittings","access","shifts","supplies","calls"};
    struct Record { const Event* first{}; const Event* last{}; int count{}; };
    std::array<Record,keys.size()> records{};
    for(const auto& event:events_) {
        int topic=-1;
        if(event.kind==Kind::RoutineDone) {
            switch(routine(event.action).site) {
                case Site::Bed: topic=Bed; break;
                case Site::Desk: case Site::Shelf: topic=Desk; break;
                case Site::Exercise: case Site::Wall: topic=Exercise; break;
                case Site::Basin: case Site::Shower: topic=Wash; break;
                default: topic=Other; break;
            }
        }
        if(event.kind==Kind::RoutinePaused) topic=Stopped;
        if(event.kind==Kind::Purchase) topic=Purchased;
        if(event.kind==Kind::CellImproved) topic=Fittings;
        if(event.kind==Kind::TierUnlocked) topic=Access;
        if(event.kind==Kind::ShiftPay) topic=Shifts;
        if(event.kind==Kind::SupplyUsed) topic=Supplies;
        if(event.kind==Kind::Called) topic=Calls;
        if(topic<0) continue;
        auto& record=records[topic];
        if(!record.first) record.first=&event;
        record.last=&event;
        ++record.count;
    }
    text<<"\nCase notes\n";
    const auto weatherKey=weather()==Weather::Rain ? "rain" : weather()==Weather::Overcast ? "overcast" : "clear";
    const auto& weatherLines=writing_->casebook.at(weatherKey);
    text<<weatherLines[(seed_+tick_/(minuteSteps()*90))%weatherLines.size()]<<" "<<clock()<<".\n";
    for(unsigned i=0;i<records.size();++i) {
        const auto& record=records[i];
        if(!record.count) continue;
        const auto& lines=writing_->casebook.at(keys[i]);
        text<<lines[(seed_+i*13+unsigned(record.last->tick/minuteSteps())+unsigned(record.count)*19)%lines.size()];
        if(record.count>1) text<<" "<<record.count<<" entries since "<<timestamp(record.first->tick,minuteSteps())<<".";
        text<<" "<<timestamp(record.last->tick,minuteSteps())<<". "<<eventText(*record.last)<<"\n";
    }
}
std::string Writing::evidence(const std::vector<Event>& events) const {
    using A=Action;
    std::array<int,5> offered{},done{};
    for(auto e:events) {
        int domain=-1;
        switch(e.action) {
        case A::Meal: case A::Soup: case A::Fruit: case A::Oats: domain=0;break;
        case A::Water: case A::Tea: domain=1;break;
        case A::Sleep: case A::Nap: domain=2;break;
        case A::Shower: case A::Wash: case A::Clothes: case A::Hands: case A::Socks: domain=3;break;
        case A::Family: case A::Talk: case A::Letter: case A::CallHome: domain=4;break;
        default: break;
        }
        if(domain<0) continue;
        if(e.kind==Kind::Requested) ++offered[domain];
        if(e.kind==Kind::Completed && !(tableMeal(e.action) && e.detail==1)) ++done[domain];
        if(e.kind==Kind::MealBite && e.detail==bitesPerMeal) ++done[domain];
    }
    std::string text;
    for(unsigned i=0;i<5;++i) {
        if(i) text+=" ";
        text+=assessments[i][done[i]>1 ? 3 : done[i]==1 ? 2 : offered[i] ? 1 : 0];
    }
    return text;
}
void Game::writeCareReport(std::ostream& out) const {
    std::array<unsigned,17> counts{};
    std::array<Tick,17> latest{};
    struct Tray { int bites{}; Tick last{}; bool closed{}; };
    std::map<unsigned,Tray> trays;
    auto mark=[&](unsigned fact,Tick tick){++counts[fact];latest[fact]=std::max(latest[fact],tick);};
    for(const auto& event:events_) {
        switch(event.kind) {
            case Kind::CareArrival: if(event.action==Action::Meal) mark(0,event.tick); break;
            case Kind::MealServed: trays[event.request].last=event.tick; break;
            case Kind::MealBite: trays[event.request]={event.detail,event.tick,false}; break;
            case Kind::Completed: case Kind::Interrupted:
                if(tableMeal(event.action)) {
                    auto tray=trays.find(event.request);
                    if(tray!=trays.end()) tray->second.closed=true;
                }
                break;
            case Kind::TapOpened: mark(4,event.tick); break;
            case Kind::FaceRinsed: mark(5,event.tick); break;
            case Kind::TowelUsed: mark(event.action==Action::Hands ? 16 : 6,event.tick); break;
            case Kind::ToiletSeated: mark(7,event.tick); break;
            case Kind::ToiletResult:
                if(!event.detail) mark(8,event.tick);
                if(event.detail&1) mark(9,event.tick);
                if(event.detail&2) mark(10,event.tick);
                break;
            case Kind::ToiletFlushed: mark(11,event.tick); break;
            case Kind::ShirtFetched: mark(12,event.tick); break;
            case Kind::Garment: mark(13,event.tick); break;
            case Kind::ShirtStowed: mark(14,event.tick); break;
            case Kind::HandsWashed: mark(15,event.tick); break;
            default: break;
        }
    }
    for(const auto& [id,tray]:trays) {
        if(tray.bites==bitesPerMeal) mark(3,tray.last);
        else if(tray.closed) mark(tray.bites ? 2 : 1,tray.last);
    }
    if(std::all_of(counts.begin(),counts.end(),[](unsigned count){return count==0;})) return;
    out<<"\nActivity details\n";
    for(unsigned i=0;i<counts.size();++i) if(counts[i]) {
        const auto choice=(seed_+unsigned(latest[i]/minuteSteps())+counts[i]*19u)%4u;
        out<<writing_->careNotes[i][choice]<<" Occurrences: "<<counts[i]<<". Latest record: "<<timestamp(latest[i],minuteSteps())<<".\n";
    }
}

}

namespace wd {
float outsideDaylight(float hour) { return saturate(std::sin((hour-5.8f)*pi/14.7f)); }
Weather Game::weather() const {
    if(!progressive_) return Weather::Clear;
    const auto minutes=(480+tick_/minuteSteps());
    unsigned pattern=seed_*0x9e3779b9u+static_cast<unsigned>(minutes/430)*0x6d2b79f5u;
    pattern^=pattern>>16;pattern*=0x85ebca6bu;pattern^=pattern>>13;
    const auto choice=pattern%9;
    if(operations_) {
        constexpr std::array skies{Weather::Clear,Weather::Clear,Weather::Overcast,Weather::Rain,Weather::Snow,
            Weather::Fog,Weather::Storm,Weather::Clear,Weather::Overcast,Weather::Rain,Weather::Clear};
        return skies[(seed_*13u+unsigned(calendarDay())*7u+unsigned(tick_/(360*minuteSteps()))*3u)%skies.size()];
    }
    return choice<5 ? Weather::Clear : choice<7 ? Weather::Overcast : Weather::Rain;
}
std::string Game::roomDescription() const {
    const auto& notes=renovations_ ? writing_->ambientExpanded : writing_->ambient;
    const auto minute=(480+tick_/minuteSteps())%1440;
    const char* time=minute<345 || minute>=1220 ? "night" : minute<640 ? "morning" : minute<1030 ? "day" : "dusk";
    using M=Motion;
    if(balanced_ && shift_.stage==ShiftStage::Working && !shift_.waitingForDoctor && phase_==Phase::Playing) {
        const auto idx=jobIndex(shift_.job);
        if(operations_ && idx==facilityJobs) {
            const auto& text=writing_->serviceWords.at("yard_work");
            return text[(seed_+unsigned(tick_/(7*minuteSteps())))%text.size()];
        }
        const auto& phrases=writing_->workshopNotes[idx][outsideDaylight(float(minute)/60.f)<.16f];
        return phrases[(seed_+unsigned(tick_/(7*minuteSteps())))%phrases.size()];
    }
    std::vector<std::string_view> eligible;
    if(confined() && phase_==Phase::Playing) return "The booth has a bunk, water and a toilet. The remaining time is marked by the door.";
    if(shopping()) return "Small trays and posted prices line the shop counter.";
    if(inCorner()) return "The wall dulls the voices from the main room. Footsteps still carry down the passage.";
    if(operations_ && publicPlace()==PublicPlace::Showers)
        return "Water carries over the tiled partitions. An officer will call time when the room closes.";
    if(operations_ && publicPlace()==PublicPlace::Infirmary) {
        if(visit_.clinic==ClinicCare::Surgery && visit_.stage==Stage::Treatment)
            return "The curtain closes across the bay. The clinician keeps the room quiet while Eli is in care.";
        if(visit_.stage==Stage::Assessment) return "The clinician sets the paper down and listens before writing.";
        if(visit_.stage==Stage::Treatment) return "The clinician pauses at the trolley and checks the chart.";
        if(visit_.stage==Stage::Leaving) return "A copy of the clinician's notes is ready for the locker.";
        constexpr std::array descriptions{
            "A clean sheet is folded across the end of the examination couch.",
            "The frosted panes catch the light above the examination bay.",
            "The trolley is wiped down between appointments. A paper chart waits on top.",
            "The curtain rings rattle against their rail when the corridor door moves."
        };
        return descriptions[(seed_+tick_/(9*minuteSteps()))%descriptions.size()];
    }
    if(operations_ && exitSceneProgress()<1.f)
        return escortedExit() ? "The officer keeps pace beside Eli through the doorway." :
            travelDestination()!=PublicPlace::Cell ? "The sounds of the previous room fall away as Eli crosses the wing." :
            "Footsteps recede towards the cells.";
    if(operations_ && publicPlace()==PublicPlace::Cell && (weather()==Weather::Snow || weather()==Weather::Fog || weather()==Weather::Storm)) {
        const char* sky=weather()==Weather::Snow ? "Snowflakes pass the bars and gather on the outer sill." :
            weather()==Weather::Fog ? "Fog softens the far wall until its edges almost disappear." :
            "Wind drives rain across the window. The light changes when the clouds flash.";
        if((tick_/(24*minuteSteps()))%3==1) return sky;
    }
    if(publicPlace()==PublicPlace::Dining) return mealQueued() ? "The line advances when another tray leaves the counter." :
        diningPlate()>=0 ? "The benches carry the scrape of trays and the sound of people eating." :
        "Conversation moves between the tables while the serving line changes shape.";
    if(publicPlace()==PublicPlace::Common) return playingSport() ? "The ball returns from the court as the others move aside." :
        "Small groups move between the benches and the open court.";
    if(phase_==Phase::Ready && community_) return "Choose a sentence and pack what Eli can carry. Begin when you are ready.";
    if(phase_==Phase::Ready && enterprise_) return "The first week's canteen hours are posted. Open Canteen timetable before starting the sentence.";
    if(phase_==Phase::Ready) eligible={"intake"};
    else if(isTerminal(phase_)) eligible={"ending"};
    else if(escapeRoute_>=0) eligible={"courtyard"};
    else if(visit_.stage==Stage::Assessment || visit_.stage==Stage::Treatment) eligible={"medical"};
    else if(shift_.job!=Action::Count)
        eligible={shift_.stage==ShiftStage::Departing || shift_.stage==ShiftStage::Returning ? "transit" : "work"};
    else if((task_.request.action==Action::Sleep || task_.request.action==Action::Nap || task_.request.action==Action::LieAwake) && view_.restBlend>.7f)
        eligible={view_.awakeRest ? "awake" : "sleep"};
    else if(view_.care.water>.50f || view_.routine.flow>.50f) eligible={"water"};
    else if(view_.pose==Pose::Walking) eligible={"walk"};
    else {
        switch(view_.care.fixture) {
            case Fixture::Dining: eligible.push_back("food");break;
            case Fixture::Washbasin: eligible.push_back("washing");break;
            case Fixture::Toilet: eligible.push_back("toilet");break;
            case Fixture::Wardrobe: eligible.push_back("clothes");break;
            default: break;
        }
        if(view_.routine.site==Site::Desk || view_.routine.site==Site::Shelf) {
            const auto m=view_.routine.motion;
            eligible.push_back(m==M::Read || m==M::Aloud || m==M::Study ? "reading" : "desk");
        }
        if(view_.routine.site==Site::Bed) eligible.push_back("bedside");
        if(view_.routine.motion==M::Exercise || view_.routine.motion==M::Push || view_.routine.motion==M::Balance)
            eligible.push_back("exercise");
        if(renovations_) {
            if(installed(CellUpgrade::Mattress) && view_.routine.site==Site::Bed) eligible.push_back("topper");
            if(installed(CellUpgrade::Training) && view_.routine.site!=Site::Desk) eligible.push_back("mat");
            if(installed(CellUpgrade::Desk)) eligible.push_back("writing_station");
            if(installed(CellUpgrade::Shower)) eligible.push_back("warm_shower");
            if(installed(CellUpgrade::Phone)) eligible.push_back("wall_phone");
        }
        if(radio_) eligible.push_back("radio");
        if(window_) eligible.push_back("wind");
        if(lamp_) eligible.push_back("lamp");
        if(roomSettings_[0]) eligible.push_back("curtain");
        if(roomSettings_[1]) eligible.push_back("fan");
        if(roomSettings_[2]) eligible.push_back("heat");
        if(roomSettings_[3]) eligible.push_back("ceiling");
        if(weather()==Weather::Rain) eligible.push_back("rain");
        else if(weather()==Weather::Overcast) eligible.push_back("overcast");
        else eligible.push_back(time);
    }
    const auto index=unsigned(tick_/((renovations_ ? 7 : 16)*minuteSteps()))+seed_*7u;
    const auto pick=eligible[index%eligible.size()];
    const auto& phrases=notes.at(std::string(pick));
    const auto turn=renovations_ ? index/eligible.size() : index;
    return phrases[(turn*13u+unsigned(pick.size()))%phrases.size()];
}
}
