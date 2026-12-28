#include "host/Wardrobe.hpp"
#include "core/Timing.hpp"

namespace wi::host {
namespace {
std::vector<Piece> required(const wardrobe::Look& outfit) {
    // A failed optional piece rolls back the whole AE batch.
    std::vector<Piece> parts{{outfit.top},{outfit.bottom},{outfit.shoes}};
    if (outfit.overlay) parts.push_back({outfit.overlay});
    return parts;
}
int prepareAll(const provider::Client& api,std::vector<Piece>& parts,const char* label,bool trace) {
    int loaded=1;
    for (auto& piece:parts) {
        const int state=api.prepare(piece);
        if (state<loaded) loaded=state;
        if (trace && state!=1)
            Services::outfitLog(std::string("Wardrobe waiting ")+label+" status="+std::to_string(state));
    }
    return loaded;
}
}
std::optional<std::vector<Piece>> Wardrobe::read(const provider::Client& api,Person actor) {
    return api.read(actor);
}
bool Wardrobe::verify(const provider::Client& api,Person actor,bool layered) const {
    auto worn=read(api,actor);
    return worn && wardrobe::matches(*worn,look(),layered);
}
Dress Wardrobe::check(const provider::Client& api,Person actor,bool layered) const {
    if (!actor || !Services::wearerAlive(actor) || (api.connected() && api.generation()!=generation_)) return Dress::Failed;
    if (busy()) return entering() && actor==actor_?Dress::Pending:Dress::Failed;
    if (actor!=dressed_) return Dress::Failed;
    if (!Services::wearerReady(actor)) return Dress::Pending;
    const auto worn=read(api,actor);
    if (!worn || worn->empty()) return Dress::Pending;
    return wardrobe::matches(*worn,look(),layered)?Dress::Dressed:Dress::Failed;
}

void Wardrobe::select(const wardrobe::Look& outfit) {
    look_=&outfit;
    target_=required(outfit);
}
void Wardrobe::requestCatalog(const club::Layout& site,const wardrobe::Look& look) {
    look_=&look;
    venue_=site.id;
    // Residency is maintained by the provider for the lifetime of the binding.
    requested_=true;
}
void Wardrobe::warmRecovery(const Services& services,const provider::Client& api) {
    // After a distant respawn, the worn stage pieces may outlive the
    // catalogue needed to read them. Only re-request a known set from this
    // save. The street snapshot is still the sole target of the restore.
    if (!requested_) {
        const auto top=services.lastLook(generation_);
        if (!top) return;
        for (const auto& site:club::layouts) {
            const auto rack=wardrobe::collection(site.id);
            const auto match=std::find_if(rack.begin(),rack.end(),[top](const auto& v){return v.top==top;});
            if (match==rack.end()) continue;
            requestCatalog(site,*match);
            break;
        }
    }
    if (requested_) {
        Piece probe{look_->top};
        api.prepare(probe);
    }
}
bool Wardrobe::stage(const World& w,const Save& save,const provider::Client& api,wardrobe::Rotation& rack) {
    const auto* site=club::layoutFor(w.venue);
    if (!site || busy() || !save.invited() || save.recovering() || !w.lucia || !w.inside ||
        !w.readable || !w.generation || w.generation!=api.generation() ||
        !w.player || !Services::wearerAlive(w.player)) return false;
    // A warm read can be a candidate, never a durable snapshot on its own.
    // The same bounded transaction waits for a cold inventory or render.
    if (Services::wearerReady(w.player)) {
        auto worn=read(api,w.player);
        if (worn && !worn->empty()) {
            if (encode(Save{3,w.player.model,*worn}).empty()) return false;
            before_=std::move(*worn);
            civilSeen_=true;
        }
    }
    missing_=0;
    actor_=w.player;
    generation_=w.generation;
    stage_=true;
    select(rack.draw(w.venue));
    reserves_=rack.reserves(w.venue);
    requestCatalog(*site,look());
    return true;
}
void Wardrobe::restore(Person who,const Save& save,u64 generation) {
    if (busy() || !who || !save.recovering() || save.model!=who.model) return;
    if (dressed_ && (who!=dressed_ || generation!=generation_)) return;
    actor_=who;
    generation_=generation;
    target_=save.street;
    assisted_=wardrobe::workTop(target_);
}
void Wardrobe::pauseRestore() {
    if (stage_) return;
    civilReads_=emptyReads_=0;
    partial_.clear();
}
void Wardrobe::reset() { *this={}; }
Dress Wardrobe::end(Dress result) {
    auto* selected=look_;
    const auto player=actor_;
    const auto generation=generation_;
    const auto unresolved=missing_;
    reset();
    if (result==Dress::Incomplete) missing_=unresolved;
    if (result==Dress::Dressed) {
        look_=selected;
        dressed_=player;
        generation_=generation;
    }
    return result;
}

bool Wardrobe::ours(std::span<const Piece> worn) const {
    // A known civil residual may still occupy a slot. An outside change
    // cannot authorize stripping a new item, even on a matching player.
    for (const auto& part:worn) {
        if (std::count_if(worn.begin(),worn.end(),[&](const Piece& p) {
                return p.item()==part.item();
            })!=1) return false;
        if (std::find(before_.begin(),before_.end(),part)!=before_.end()) continue;
        if (!look().contains(part.item()) &&
            !(replaced_ && replaced_->contains(part.item()))) return false;
    }
    return true;
}

bool Wardrobe::leftover(const Piece& part) const {
    if (look().contains(part.item())) return false;
    return std::find(before_.begin(),before_.end(),part)!=before_.end() ||
           (replaced_ && replaced_->contains(part.item()));
}

// ABI 2 distinguishes a successful zero-length public snapshot from an
// unreadable ped. Zero can neither open a shift nor retire the backup.
Dress Wardrobe::emptyInventory(const Save& save,const provider::Client& api,RestoreStats* stats) {
    if (stats) { stats->block("empty"); ++stats->empty; }
    if (civilReads_ && stats) ++stats->divergent;
    civilReads_=0;
    complete_=civilSeen_=false;
    partial_.clear();
    missing_=0;
    if (!emptyReads_++) emptyAt_=elapsed_;
    if (stage_) {
        // A short render rebuild can still publish the same uniform. A
        // persistent empty result belongs to civil recovery, never a redraw.
        if (change_==wardrobe::Change::Submitted && emptyReads_>=3 && elapsed_-emptyAt_>=1500)
            return end(Dress::Failed);
        return Dress::Pending;
    }
    if (assisted_ || emptyReads_<3 || elapsed_-emptyAt_<750 || !api.idle()) return Dress::Pending;
    if (!save.recovering() || save.model!=actor_.model || save.street!=target_ || refills_>=2 || (stats && stats->refills>=2))
        return end(Dress::Failed);
    const auto ready=prepareAll(api,target_,"restore",false);
    if (ready<0 || target_!=save.street) return end(Dress::NotReady);
    if (!ready) return Dress::Pending;
    const auto result=api.restoreEmpty(actor_,save);
    emptyReads_=0;
    if (result==AE2_BUSY || result==AE2_LOADING) return Dress::Pending;
    ++refills_;
    if (stats) ++stats->refills;
    if (result!=AE2_OK && result!=AE2_FAILED) return end(Dress::Failed);
    // A failed second wear may have compensated the first. Reobserve the
    // full inventory before deciding between a refill and a partial repair.
    change_=wardrobe::Change::Submitted;
    submittedAt_=elapsed_;
    ++applications_;
    if (stats) ++stats->actions;
    return Dress::Pending;
}

Dress Wardrobe::tick(u32 dt,const World& w,Save& save,const Services& services,const provider::Client& api,bool diagnostics,
                     RestoreStats* stats) {
    if (!busy()) return Dress::Idle;
    if (w.player!=actor_ || w.generation!=generation_ || api.generation()!=generation_ || !w.lucia ||
        !w.readable || !Services::wearerAlive(actor_) || (stage_ && (!w.inside || w.venue!=venue_))) return end(Dress::Failed);
    // All catalogue probes, alternate sets and delayed submissions share
    // one deadline. A legacy WI02 awaiting the player's own choice only
    // observes the inventory and must never expire into a new capture.
    if (!assisted_ && u64(elapsed_)+dt>=technical::streamMs) {
        if (stats) stats->block("timeout");
        if (diagnostics) Services::outfitLog("Wardrobe timeout, phase="+std::to_string(static_cast<int>(change_)));
        if (change_!=wardrobe::Change::Submitted) return end(Dress::NotReady);
        return end(missing_?Dress::Incomplete:Dress::Failed);
    }
    elapsed_+=dt;
    if (elapsed_<next_) return Dress::Pending;
    next_=elapsed_+160;
    auto worn=read(api,actor_);
    const bool trace=diagnostics && elapsed_>=traceAt_;
    if (trace) traceAt_=elapsed_+1800;
    if (!worn || !Services::wearerReady(actor_)) {
        if (stats) { stats->block(worn?"render":"unreadable"); ++stats->gaps; }
        missing_=emptyReads_=0;
        civilSeen_=complete_=false;
        partial_.clear();
        if (!stage_) {
            pauseRestore();
            if (!assisted_ && !worn && elapsed_>=1000) warmRecovery(services,api);
        }
        return Dress::Pending;
    }
    if (stats && !stage_) stats->last=*worn;
    if (worn->empty()) return emptyInventory(save,api,stats);
    emptyReads_=0;
    auto action=wardrobe::decide(change_,stage_,actor_.model,save,stage_?before_:target_,*worn,look());
    // A native wear can replace the old slot automatically, or leave
    // it alongside the new one. Only clean leftovers actually read back.
    const bool trimEntry=stage_ && action==wardrobe::Action::Confirm &&
        std::any_of(worn->begin(),worn->end(),[&](const Piece& p){return leftover(p);});
    if (trimEntry) action=wardrobe::Action::Wait;
    if (action==wardrobe::Action::Reject) {
        if (stage_ && change_==wardrobe::Change::Preparing && !save.recovering() && wardrobe::workTop(*worn))
            return end(Dress::ResidualTop);
        return end(Dress::Failed);
    }
    if (!stage_) {
        if (stats) ++stats->reads;
        // A legacy WI02 with a performer's top is not an outfit to apply.
        // Only acknowledge a complete civil outfit chosen in the game.
        const bool matches=assisted_ ? wardrobe::civilChoice(*worn) : action==wardrobe::Action::Confirm;
        if (matches) {
            // MetaPed can briefly show every piece before rebuilding slots.
            // Hold the original throughout the same settle interval as a
            // repair. No elapsed time alone can retire the recovery record.
            if (!civilReads_ || civilVenue_!=w.venue || !wardrobe::sameInventory(partial_,*worn)) {
                civilAt_=elapsed_;
                civilReads_=0;
                civilVenue_=w.venue;
                partial_=*worn;
            }
            if (++civilReads_<3 || elapsed_-civilAt_<750 || !api.idle()) return Dress::Pending;
            Save clean{save.messages,0,{},save.language};
            if (!services.store(generation_,clean)) return end(Dress::SaveFailed);
            save=std::move(clean);
            return end(Dress::Restored);
        }
        if (civilReads_) {
            if (stats) ++stats->divergent;
            pauseRestore();
        }
        if (assisted_) return Dress::Pending;
        if (!wardrobe::repairable(*worn,target_)) {
            if (stats) { stats->block("foreign"); ++stats->foreign; }
            partial_.clear();
            return Dress::Pending;
        }
        if (action!=wardrobe::Action::Wait && !wardrobe::sameInventory(partial_,*worn)) {
            partial_=*worn;
            return Dress::Pending;
        }
    }
    if (action==wardrobe::Action::Capture ||
        (action==wardrobe::Action::Prepare && stage_ && !civilSeen_)) {
        if (encode(Save{save.messages,actor_.model,*worn,save.language}).empty()) return end(Dress::Failed);
        before_=std::move(*worn);
        civilSeen_=true;
        return Dress::Pending;
    }
    if (action==wardrobe::Action::Confirm) {
        // MetaPed can report a complete outfit for one frame while
        // swapping LOD. Require the next independent read to agree.
        if (complete_) return end(Dress::Dressed);
        complete_=true;
        partial_.clear();
        missing_=0;
        return Dress::Pending;
    }
    // The same shift operation handles a visit, the regular job and WI02
    // recovery. Once applied, always re-read before computing the next delta.
    if (action==wardrobe::Action::Wait) {
        complete_=false;
        missing_=stage_?wardrobe::missing(*worn,look()):0;
        if (!wardrobe::sameInventory(partial_,*worn)) {
            partial_=std::move(*worn);
            return Dress::Pending;
        }
        if (!api.idle() || (!trimEntry && elapsed_-submittedAt_<750)) return Dress::Pending;
        // An extra automatic accessory does not invalidate a complete
        // outfit. Only guard the destructive part of a further change.
        if (stage_ && !ours(*worn)) {
            if (stats) stats->block("foreign");
            return end(Dress::Failed);
        }
        if (stats && stage_ && missing_) stats->block("partial");
        if (applications_>=4 && stage_ && !trimEntry) return end(Dress::Incomplete);
        if (diagnostics && stage_)
            Services::outfitLog("Wardrobe required slots missing="+std::to_string(missing_)+
                                " after application "+std::to_string(applications_));
    }
    const bool first=action==wardrobe::Action::Prepare;
    // Keep the confirmed ABI order for WI02. Later reads may permute but
    // can never change that snapshot, including on a deferred submission.
    if (stage_ && first && before_!=*worn) before_=*worn;
    const int backupReady=prepareAll(api,before_,"backup",trace);
    if (backupReady<0) {
        if (stats) stats->block("backup");
        return end(Dress::NotReady);
    }
    const bool changeSet=stage_ && !trimEntry && venue_==Venue::Hearts && !replaced_ && applications_>=2;
    const auto* candidate=look_;
    std::vector<Piece> reserve;
    int targetReady=changeSet?0:prepareAll(api,target_,stage_?"outfit":"restore",trace);
    if (!stage_ && target_!=save.street) return end(Dress::NotReady);
    if (changeSet || (stage_ && first && targetReady!=1 && (targetReady<0 || elapsed_>=3000))) {
        // Probe one reserve per tick. A slow primary can still become ready
        // before a replacement. Never select on a partial preparation.
        for (size_t i=0;i<reserves_.size();++i) {
            const auto* next=reserves_[reserveIndex_];
            if (next!=look_ && (!changeSet || wardrobe::alternate(look(),*next))) {
                reserve=required(*next);
                targetReady=prepareAll(api,reserve,"reserve",trace);
                if (targetReady==1) {
                    candidate=next;
                    break;
                }
                reserveIndex_=(reserveIndex_+1)%reserves_.size();
                return Dress::Pending;
            }
            reserveIndex_=(reserveIndex_+1)%reserves_.size();
        }
    }
    if (targetReady<0) {
        if (stats) stats->block("prepare");
        return end(missing_?Dress::Incomplete:Dress::NotReady);
    }
    if (!targetReady || !backupReady) return Dress::Pending;
    if (!changeSet && candidate!=look_) {
        look_=candidate;
        target_=std::move(reserve);
    }
    if (first) reserveIndex_=0;
    const auto& chosen=*candidate;
    auto& wanted=changeSet ? reserve : target_;
    if (first) {
        if (stage_) {
            Save backup{save.messages,actor_.model,before_,save.language};
            if (!services.store(generation_,backup)) return end(Dress::SaveFailed);
            save=std::move(backup);
        }
        change_=wardrobe::Change::Prepared;
    }
    // Never order removal on credit. At the desk (including a change of
    // set), first add the destination. In the opposite direction keep the
    // club layers until *every* exact civil piece has been read back.
    std::vector<Piece> wear;
    for (const auto& part:wanted) {
        if (std::none_of(worn->begin(),worn->end(),[&](const Piece& item) {
            return item.key==part.key && item.variant==part.variant &&
                   (!part.category || item.category==part.category);
        })) wear.push_back(part);
    }
    std::vector<u32> remove;
    const bool covered=stage_ ? change_==wardrobe::Change::Submitted && !changeSet &&
        wardrobe::wearing(*worn,chosen.top) && wardrobe::wearing(*worn,chosen.bottom) : wear.empty();
    if (covered) {
        for (auto it=worn->rbegin();it!=worn->rend();++it) {
            const auto item=it->item();
            if (stage_ ? leftover(*it) : wardrobe::stageItem(item) && !wardrobe::wearing(wanted,item))
                remove.push_back(item);
        }
    }
    if (remove.empty() && wear.empty()) return end(Dress::Failed);
    if (wear.empty() ? trims_>=2 : applications_>=4)
        return end(stage_?Dress::Incomplete:Dress::Failed);
    const int result=api.apply(actor_,*worn,wear,remove);
    if (result!=AE2_OK) {
        if (result==AE2_BUSY || result==AE2_LOADING) return Dress::Pending;
        if (stats) stats->block(result==AE2_CONFLICT?"conflict":"apply");
        if (diagnostics) Services::outfitLog("Wardrobe request rejected, result="+std::to_string(result));
        // Never retry a stale comparison using a different snapshot on entry.
        // A failed or partial write retains the already persisted street outfit.
        return end(Dress::Failed);
    }
    if (changeSet) {
        replaced_=look_;
        look_=&chosen;
        target_=std::move(reserve);
    }
    change_=wardrobe::Change::Submitted;
    partial_.clear();
    if (wear.empty()) ++trims_;
    else ++applications_;
    if (!stage_ && stats) ++stats->actions;
    submittedAt_=elapsed_;
    if (diagnostics) {
        traceAt_=0;
        Services::outfitLog("Wardrobe applied after "+std::to_string(elapsed_)+" ms");
    }
    return Dress::Pending;
}
bool Wardrobe::layer(const provider::Client& api,Person actor,bool wear) const {
    if (!Services::wearerAlive(actor)) return false;
    const u32 outer=look().overlay;
    if (!outer) return true;
    auto worn=read(api,actor);
    if (!worn || !wardrobe::basePresent(*worn,look())) return false;
    if (wardrobe::wearing(*worn,outer)==wear) return true;
    if (!wear) return api.apply(actor,*worn,{},std::span{&outer,1})==AE2_OK;
    Piece garment{outer};
    return api.prepare(garment)==1 && api.apply(actor,*worn,std::span{&garment,1},{})==AE2_OK;
}
}
