#include "sim.hpp"
#include <sstream>

namespace wd {
namespace {
using M=MedicalMeasure;
using N=Need;
using A=Action;
constexpr int recoveryPerMinute=22;
constexpr std::array<const char*,medicalMeasureCount> names{
    "Health","Illness","Hydration","Food","Sleep","Warmth","Stamina","Ventilation","Bladder","Bowels"
};
// Each meter reads as a reserve. The illness meter is shown separately as symptom burden.
constexpr std::array<std::array<int,3>,medicalMeasureCount> bands{{
    {2450,4850,7550},{2600,4800,9500},{3000,5200,6900},{2700,4650,6200},
    {2000,3900,6200},{1800,4200,6800},{1200,3200,6100},{2250,4500,6500},
    {1800,3500,5100},{1800,3300,4750}
}};
int grade(const HealthReading& reading,M measure) {
    const int i=int(measure), value=reading.levels[i];
    return int(bands[i].end()-std::upper_bound(bands[i].begin(),bands[i].end(),value));
}
std::string percent(int value) {
    return std::to_string(value==0 ? 0 : std::max(1,value/100))+"%";
}
std::string measurement(const HealthReading& reading,M measure) {
    const auto value=reading.levels[int(measure)];
    if(measure==M::Illness) return percent(10000-value)+" symptom burden";
    if(measure==M::Bladder || measure==M::Bowels) return percent(10000-value)+" full";
    return percent(value);
}
std::string_view condition(const HealthReading& reading) {
    if(reading.levels[int(M::Health)]==0) return "Deceased";
    if(grade(reading,M::Health)==3) return "Critical";
    if(grade(reading,M::Health)==2 || grade(reading,M::Illness)>=2) return "Unwell";
    if(grade(reading,M::Health)==1 || grade(reading,M::Illness)==1 ||
       grade(reading,M::Hydration)>=2 || grade(reading,M::Food)>=2 || grade(reading,M::Sleep)>=2 ||
       grade(reading,M::Warmth)>=2 || grade(reading,M::Stamina)>=2) return "Needs attention";
    return "Stable";
}
std::string_view treatment(Aid aid,bool workplace) {
    switch(aid) {
        case Aid::Water: return "Help with drinking water";
        case Aid::Food: return "Help with food";
        case Aid::Bedding: return workplace ? "Support for warmth and comfort" : "Warmth and bedding adjustment";
        case Aid::Listening: return "Reassurance and time to talk";
        case Aid::Rest: return "Supported rest and recovery";
        default: return "";
    }
}
}

std::string_view clinicName(ClinicCare care) {
    switch(care) {
        case ClinicCare::Exam: return "Medical examination";
        case ClinicCare::Support: return "Bedside treatment";
        case ClinicCare::Injection: return "Prescribed injection";
        case ClinicCare::Surgery: return "Surgical treatment";
        default: return "Medical visit";
    }
}
std::string Game::clinicBarrier(ClinicCare care) const {
    if(!operations_ || phase_!=Phase::Playing || publicPlace()!=PublicPlace::Infirmary ||
        !facilityOpen(PublicPlace::Infirmary) || care<=ClinicCare::None || care>=ClinicCare::Count)
        return "Visit the infirmary during clinic hours.";
    if(publicArrival()<1.f || visit_.stage!=Stage::Idle) return "Wait until the clinician is ready.";
    if(care==ClinicCare::Exam) return {};
    const auto exam=std::find_if(medicalRecords_.rbegin(),medicalRecords_.rend(),[&](const auto& record) {
        return record.called>=prison_.entranceTick && record.clinic==ClinicCare::Exam && record.assessment && record.interrupted==Stage::Idle;
    });
    if(exam==medicalRecords_.rend() || tick_-exam->called>120*minuteSteps())
        return "Ask for a medical examination first.";
    if(care==ClinicCare::Surgery && (health_>3650 || illness_<4800))
        return "The clinician finds no reason for surgery at present.";
    if(care==ClinicCare::Injection && illness_<1900) return "The clinician finds no illness that calls for an injection.";
    if(care==ClinicCare::Support && health_>=8300 && illness_<1600 &&
        need(N::Food)>5700 && need(N::Hydration)>5700 && need(N::Warmth)>5700 &&
        need(N::Sleep)>5000 && need(N::Stamina)>5000)
        return "The clinician recommends routine care in the cell.";
    return {};
}

void Game::planMedicalCare() {
    if(!balanced_) {
        visit_.aid=need(N::Hydration)<6900 ? Aid::Water : need(N::Food)<5750 ? Aid::Food :
            (need(N::Warmth)<6800 || need(N::Bedding)<6400) ? Aid::Bedding : Aid::Listening;
        return;
    }
    struct Choice { int urgency; Aid aid; };
    std::array<Choice,4> choices{{
        {(6900-need(N::Hydration))*12/10,Aid::Water},
        {6500-need(N::Food),Aid::Food},
        {std::max(6700-need(N::Warmth),(6250-need(N::Bedding))/2),Aid::Bedding},
        {std::max(5750-need(N::Sleep),6000-need(N::Stamina)),Aid::Rest}
    }};
    std::stable_sort(choices.begin(),choices.end(),[](Choice a,Choice b){return a.urgency>b.urgency;});
    visit_.aid=choices.front().urgency>0 ? choices[0].aid : Aid::Listening;
    visit_.secondary=choices[1].urgency>=1250 ? choices[1].aid : Aid::None;
}
int Game::medicalBenefit() {
    const auto separation=tick_-lastVisit_;
    const auto recovery=balanced_ ? separation/minuteSteps()*recoveryPerMinute : separation/2;
    medicalFatigue_=std::max(0,medicalFatigue_-static_cast<int>(std::min<Tick>(recovery,balanced_ ? 2750 : 2250)));
    const int effect=std::max(balanced_ ? 420 : 360,2400-medicalFatigue_);
    medicalFatigue_=std::min(2750,medicalFatigue_+(balanced_ ? 1090 : 1180));
    return effect;
}
void Game::applyMedicalAid(Aid aid,int effect) {
    switch(aid) {
        case Aid::Water:
            relief(N::Hydration,balanced_ ? effect*3/2 : effect*2);
            if(balanced_) {fluid_+=effect;relief(N::Focus,effect/6);}
            break;
        case Aid::Food:
            relief(N::Food,effect+effect/3);
            if(balanced_) {foodTransit_+=effect;relief(N::Stamina,effect/5);}
            break;
        case Aid::Bedding:
            if(visit_.worksite==A::Count && visit_.clinic==ClinicCare::None) blanket_=true;
            relief(N::Warmth,effect);relief(N::Bedding,effect);
            break;
        case Aid::Rest:
            relief(N::Stamina,effect);relief(N::Sleep,effect/3);relief(N::Posture,effect/2);
            break;
        case Aid::Listening:
            relief(N::Expression,effect);
            if(balanced_) {relief(N::Confidence,effect/2);shaken_=std::max(0,shaken_-effect/3);}
            break;
        default: break;
    }
}

HealthReading Game::healthReading() const {
    return {tick_,{health_,10000-illness_,need(N::Hydration),need(N::Food),need(N::Sleep),
        need(N::Warmth),need(N::Stamina),need(N::Ventilation),need(N::Toileting),need(N::Bowels)}};
}
std::string_view Game::medicalCondition() const { return condition(healthReading()); }

void Game::recordMedicalEvent(Kind kind,Request request,int detail) {
    if(kind==Kind::Called) {
        medicalRecords_.push_back({request.id,tick_,detail ? A(detail-1) : A::Count});
        medicalRecords_.back().clinic=visit_.clinic;
        medicalRecords_.back().emergency=visit_.emergency;
        return;
    }
    if(!hasMedicalReport() || medicalRecords_.back().request!=request.id) return;
    auto& record=medicalRecords_.back();
    if(kind==Kind::Assessed) {
        record.assessment=healthReading();
        record.planned=Aid(detail);
        record.secondary=visit_.secondary;
    } else if(kind==Kind::VisitInterrupted) record.interrupted=Stage(detail);
}
std::string Game::medicalStatus(const MedicalRecord& record) const {
    switch(record.interrupted) {
        case Stage::Approaching: return "The visit ended before staff arrived.";
        case Stage::Assessment: return "Staff arrived. The assessment ended before they could record findings.";
        case Stage::Treatment: return "Staff recorded their assessment. Planned care was interrupted.";
        case Stage::Leaving: return "Staff finished care before the visit ended.";
        default: break;
    }
    if(visit_.request.id==record.request) {
        switch(visit_.stage) {
            case Stage::Approaching: return "Medical staff are on the way. The assessment is pending.";
            case Stage::Assessment: return "Medical staff are assessing Eli. Their findings are pending.";
            case Stage::Treatment: return "The assessment is complete and care is underway.";
            case Stage::Leaving: return "Staff finished care and are preparing to leave.";
            default: break;
        }
    }
    return "Visit complete.";
}
std::string Game::medicalHint(M measure) const {
    if(confined() && measure!=M::Illness && measure!=M::Health)
        return "Use the essential care available in the booth. Ordinary activities return when confinement ends.";
    if(shift_.job!=A::Count) {
        if(shift_.waitingForDoctor || shift_.stage==ShiftStage::Returning)
            return "Resume ordinary care once Eli returns to the cell.";
        return "If Eli is too unwell to continue, end the shift early or call the emergency doctor.";
    }
    switch(measure) {
        case M::Health:
            return "Check water, food, warmth and sleep below. Put off strenuous activities while those needs are low.";
        case M::Illness:
            if(visit_.stage!=Stage::Idle) return "Let the visit finish and watch how his condition changes after care.";
            return "Keep water, regular meals, warmth and sleep available. If his condition worsens, call medical staff.";
        case M::Hydration:
            return "Choose Drink Water under Meals. The tap is free, and Eli can ask for another cup when needed.";
        case M::Food:
            if(communal_) return facilityOpen(PublicPlace::Dining) ?
                "Visit the dining hall while service is open, or use food from the Pantry." :
                "Check the daily timetable for the next service. Food already in the Pantry can be eaten in the cell.";
            if(classic_ || mealsAvailable()>0) return "Choose Eat a Meal under Meals. A portion is available now.";
            if(stock(11)>0 && unavailable(A::Oats).empty()) return "Today's free portions are used. Rolled oats are available in Meals.";
            if(stock(10)>0 && unavailable(A::Fruit).empty()) return "Today's free portions are used. An apple is available in Meals.";
            return "Today's free portions are used. Look for food in Property or wait for the midnight issue.";
        case M::Sleep:
            if(radio_ || lamp_ || roomSettings_[3])
                return "Switch off the radio and lights that are on, then choose Sleep under Body.";
            return "Choose Sleep under Body. The length of rest depends on how tired Eli is and the time of day.";
        case M::Warmth:
            if(window_) return "Close the window to cut the draft, then put the blanket on.";
            if(!blanket_) return "Turn on the Blanket switch to help Eli warm up.";
            if(expanded_ && (!progressive_ || roomSwitchLevel(6)<=progressLevel_) && !switchOn(6))
                return "The blanket is on. Try turning on the Heater switch too.";
            return "Keep the blanket on and check warmth again after a while.";
        case M::Stamina:
            return unavailable(A::RestLegs).empty() && catalogueShows(A::RestLegs) ?
                "Choose Rest After Exertion under Body. Leave hard exercise until his strength returns." :
                "Leave hard exercise for later. Time idle or asleep lets Eli regain strength.";
        case M::Air:
            if(!window_ && need(N::Warmth)>=4200) return "Open the Window switch briefly to bring fresh air into the cell.";
            if(expanded_ && (!progressive_ || roomSwitchLevel(5)<=progressLevel_) && !switchOn(5) && need(N::Warmth)>=4200)
                return "Try the Fan switch if the room still feels stuffy.";
            return "Watch his warmth as you air the cell. Close the window if the draft becomes too cold.";
        case M::Bladder: case M::Bowels:
            return "Choose Use the Toilet under Body. Eli may need time and privacy to finish.";
        default: return {};
    }
}

void Game::writeMedicalVisit(std::ostream& out,const MedicalRecord& record) const {
    const auto place=record.clinic!=ClinicCare::None ? "Infirmary" : record.worksite==A::Count ? "Cell" : jobInfo(record.worksite).room;
    out<<timestamp(record.called,minuteSteps())<<" / "<<place<<"\n"<<medicalStatus(record)<<"\n";
    if(operations_) {
        if(record.clinic!=ClinicCare::None) out<<clinicName(record.clinic)<<".\n";
        if(record.emergency) out<<"Emergency call.\n";
        if(record.unjustified) out<<"I found no urgent reason for dispatch and referred the call to the duty desk. Routine checks are available at the infirmary.\n";
        if(record.assessment) {
            const auto& reading=*record.assessment;
            out<<"Assessment / "<<condition(reading)<<".\n";
            const std::array checks{M::Illness,M::Hydration,M::Food,M::Sleep,M::Warmth,M::Stamina,M::Air,M::Bladder,M::Bowels};
            int concerns=0;
            for(auto measure:checks) {
                const int m=int(measure), band=grade(reading,measure);
                if(band==0 || (concerns>=4 && band<2)) continue;
                out<<writing_->medicalNotes[m][band][(seed_+record.request*17u+m*7u)%medicalVariants]<<"\n";
                ++concerns;
            }
            if(!concerns) out<<"The examination found no immediate care needs.\n";
            if(record.unjustified) out<<"No emergency treatment was indicated.\n";
            else if(record.clinic==ClinicCare::Exam) out<<"The clinician recorded these findings before offering further care.\n";
            else if(record.planned!=Aid::None) out<<(record.afterCare ? "Care provided / " : "Care planned / ")<<treatment(record.planned,record.worksite!=A::Count)<<".\n";
            if(record.secondary!=Aid::None) out<<"Additional care / "<<treatment(record.secondary,record.worksite!=A::Count)<<".\n";
        }
        if(record.afterCare) {
            out<<"After care / "<<condition(*record.afterCare)<<".\n";
            out<<(record.benefit<2250 ? "Recent repeat calls limited how much this visit could help." : "Staff provided the intended treatment.")<<"\n";
        }
        return;
    }
    if(record.assessment) {
        const auto& reading=*record.assessment;
        out<<"Exam at "<<timestamp(reading.tick,minuteSteps())<<" / "<<condition(reading)
           <<" / Health "<<measurement(reading,M::Health)<<" / Illness "<<measurement(reading,M::Illness)<<"\n";
        out<<"At exam / Water "<<measurement(reading,M::Hydration)<<", food "<<measurement(reading,M::Food)
           <<", sleep "<<measurement(reading,M::Sleep)<<", warmth "<<measurement(reading,M::Warmth)
           <<", stamina "<<measurement(reading,M::Stamina)<<".\n";
        out<<(record.afterCare ? "Care provided / " : "Care planned / ")<<treatment(record.planned,record.worksite!=A::Count);
        out<<".\n";
        if(record.secondary!=Aid::None)
            out<<(record.afterCare ? "Additional care provided / " : "Additional care planned / ")
               <<treatment(record.secondary,record.worksite!=A::Count)<<".\n";
    }
    if(record.afterCare) {
        const auto& after=*record.afterCare;
        const auto& before=*record.assessment;
        out<<"Immediately after care at "<<timestamp(after.tick,minuteSteps())<<" / "<<condition(after)
           <<" / Health "<<measurement(after,M::Health)<<" / Illness "<<measurement(after,M::Illness)<<"\n";
        const auto strength=record.benefit*100/2400;
        out<<"Treatment strength / "<<strength<<"%. ";
        if(strength<95) out<<"Several recent treatments reduced the effect of this visit.";
        else out<<"Staff were able to provide a full treatment.";
        out<<"\n";
        for(auto aid:{record.planned,record.secondary}) {
            const auto helped=aid==Aid::Water ? M::Hydration : aid==Aid::Food ? M::Food :
                aid==Aid::Bedding ? M::Warmth : aid==Aid::Rest ? M::Stamina : M::Count;
            if(helped!=M::Count) out<<names[int(helped)]<<" / "<<measurement(before,helped)<<" at exam, "<<measurement(after,helped)<<" after care.\n";
        }
    }
}

bool Game::canReadMedicalReport() const {
    return hasMedicalReport() && (!operations_ || service_.discardedVisits.size()<medicalRecords_.size());
}
std::string Game::medicalReport() const {
    if(!canReadMedicalReport()) return "Call medical staff to start a health report.";
    const auto retained=[&](unsigned id) {
        return !operations_ || std::find(service_.discardedVisits.begin(),service_.discardedVisits.end(),id)==service_.discardedVisits.end();
    };
    unsigned current=unsigned(medicalRecords_.size()-1);
    while(!retained(current) && current>0) --current;
    const auto& record=medicalRecords_[current];
    const auto reading=healthReading();
    std::ostringstream out;
    out<<"Eli Mercer / Visit "<<current+1<<"\n";
    out<<medicalStatus(record)<<"\n";
    if(record.assessment && !operations_) out<<"Exam / "<<condition(*record.assessment)<<" / Health "<<measurement(*record.assessment,M::Health)<<"\n";
    if(record.afterCare && !operations_) {
        out<<"Treatment strength / "<<record.benefit*100/2400<<"%.";
        if(balanced_) {
            const auto remaining=std::max<Tick>(0,(medicalFatigue_+recoveryPerMinute-1)/recoveryPerMinute-(tick_-lastVisit_)/minuteSteps());
            if(remaining) out<<" Full strength returns in about "<<remaining<<" game minutes.";
        }
        out<<"\n";
    }
    out<<(operations_ ? "\nCurrent condition / " : "\nLive readings / ")<<clock()<<"\n";
    if(crisisWarning()) out<<"Eli has reported feeling unsafe alone. Arrange medical contact promptly.\n\n";
    if(field_.clock.motion.enabled && !isTerminal(phase_) && (field_.clock.motion.endurance>0 || plan_.runs>0)) {
        const auto pool=writing_->communityWords.find(grade(reading,M::Stamina)>0 ? "gallery_clinic_breath" : "gallery_clinic_ready");
        if(pool!=writing_->communityWords.end()) {
            const auto& lines=pool->second;
            out<<"Exertion and recovery\n"<<lines[(seed_+record.request*13u+plan_.runs)%lines.size()]<<"\n\n";
        }
    }
    if(isTerminal(phase_)) {
        out<<conditionWords()<<"\n";
        return out.str();
    }
    if(!record.assessment) {
        out<<"Staff findings will appear once the assessment is complete.\n\n";
    }
    std::array<M,medicalMeasureCount> sorted{M::Health,M::Illness,M::Hydration,M::Food,M::Sleep,
        M::Warmth,M::Stamina,M::Air,M::Bladder,M::Bowels};
    const auto priority=[&](M measure) {
        const auto value=grade(reading,measure);
        const int reserve=reading.levels[int(measure)];
        return value*10000-((value==0) ? 0 : reserve)+(measure<=M::Warmth ? 2200 : 0);
    };
    std::stable_sort(sorted.begin(),sorted.end(),[&](M a,M b){return priority(a)>priority(b);});
    const auto note=[&](M measure) {
        const int m=int(measure), band=grade(reading,measure);
        const auto variant=(seed_+record.request*17u+unsigned(m)*7u)%medicalVariants;
        out<<names[m];
        if(!operations_) out<<" / "<<measurement(reading,measure);
        out<<"\n"<<writing_->medicalNotes[m][band][variant]<<"\n";
    };
    const bool concerns=grade(reading,sorted.front())!=0;
    out<<(concerns ? "What Eli needs next\n" : "Eli's immediate needs are covered. Check again after work or a long rest.\n");
    std::size_t shown=0;
    while(shown<3 && grade(reading,sorted[shown])>0) {
        note(sorted[shown]);out<<medicalHint(sorted[shown])<<"\n\n";
        ++shown;
    }
    if(record.assessment) {
        out<<"Staff findings and care\n";
        writeMedicalVisit(out,record);
        out<<"\n";
    }
    out<<"Other readings\n";
    for(;shown<sorted.size();++shown) {
        note(sorted[shown]);
        if(grade(reading,sorted[shown])>0) out<<medicalHint(sorted[shown])<<"\n";
        out<<"\n";
    }
    if(current>0) {
        bool opened=false;
        for(unsigned i=0;i<current;++i) {
            if(!retained(i)) continue;
            if(!opened) {out<<"Earlier medical visits\n";opened=true;}
            out<<"Visit "<<i+1<<" / ";
            writeMedicalVisit(out,medicalRecords_[i]);
            out<<"\n";
        }
    }
    return out.str();
}
}
