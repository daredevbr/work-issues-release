#include "host/Wardrobe.hpp"
#include <cstdio>

namespace wi::host {
namespace {
bool prepareAll(const provider::Client& api,std::vector<Piece>& parts,const char* label,bool trace) {
    bool loaded=true;
    for (auto& piece:parts) {
        const int state=api.prepare(piece);
        loaded&=state==1;
        if (trace && state!=1) {
            char detail[115]{};
            std::snprintf(detail,sizeof(detail),"Wardrobe waiting %s item=%08X pack=%08X variant=%08X status=%d",
                label,piece.item(),u32(piece.key>>32),piece.variant,state);
            log(detail);
        }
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

void Wardrobe::select(const wardrobe::Look& outfit) {
    look_=&outfit;
    target_={{outfit.top},{outfit.bottom},{outfit.shoes}};
    if (outfit.overlay) target_.push_back({outfit.overlay});
    necklace_={outfit.necklace};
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
    if (!site || busy() || !save.invited() || save.recovering() || !w.lucia || !w.inside) return false;
    auto worn=read(api,w.player);
    if (!worn || worn->empty() || encode(Save{3,w.player.model,*worn}).empty()) return false;
    before_=std::move(*worn);
    actor_=w.player;
    generation_=w.generation;
    stage_=true;
    select(rack.draw(w.venue));
    requestCatalog(*site,look());
    return true;
}
void Wardrobe::restore(Person who,const Save& save,u64 generation) {
    if (busy() || !who || !save.recovering() || save.model!=who.model) return;
    actor_=who;
    generation_=generation;
    target_=save.street;
}
void Wardrobe::reset() { *this={}; }
Dress Wardrobe::end(Dress result) {
    auto* selected=look_;
    reset();
    if (result==Dress::Dressed) look_=selected;
    return result;
}

Dress Wardrobe::tick(u32 dt,const World& w,Save& save,const Services& services,const provider::Client& api,bool diagnostics) {
    if (!busy()) return Dress::Idle;
    if (w.player!=actor_ || w.generation!=generation_ || !w.lucia ||
        !w.readable || !alive(actor_) || (stage_ && (!w.inside || w.venue!=venue_))) return end(Dress::Failed);
    elapsed_+=dt;
    if (elapsed_>10000) {
        if (diagnostics) log("Wardrobe timeout, applications="+std::to_string(tries_));
        return end(Dress::Failed);
    }
    if (elapsed_<next_) return Dress::Pending;
    next_=elapsed_+160;
    auto worn=read(api,actor_);
    const bool trace=diagnostics && elapsed_>=traceAt_;
    if (trace) traceAt_=elapsed_+1800;
    if (!worn || !nat::isPedReadyToRender(ped(actor_))) {
        if (!stage_ && !worn && elapsed_>=1000) warmRecovery(services,api);
        if (trace) log(worn?"Wardrobe waiting for player render":"Wardrobe read incomplete.");
        return Dress::Pending;
    }
    if (trace && applied_) {
        std::string items="Wardrobe observed";
        for (auto& part:*worn) {
            char tag[32]{};
            std::snprintf(tag,sizeof(tag)," %08X/%08X",part.item(),part.category);
            items+=tag;
        }
        log(items);
    }
    if (stage_ && applied_ && wardrobe::matches(*worn,look(),true)) return end(Dress::Dressed);
    if (!stage_ && wardrobe::originalPresent(*worn,target_)) {
        Save clean{save.messages,0,{},save.language};
        if (!services.store(generation_,clean)) return end(Dress::SaveFailed);
        save=std::move(clean);
        return end(Dress::Restored);
    }
    if (tries_>=4) return end(Dress::Failed);
    // Never block a shift on an accessory. Freeze the set at the first
    // application, once the essential garments and the backup are ready.
    const bool accessoryReady=stage_ && !applied_ && necklace_.item() && api.prepare(necklace_)==1;
    const bool targetReady=prepareAll(api,target_,stage_?"outfit":"restore",trace);
    const bool backupReady=prepareAll(api,before_,"backup",trace);
    // The native club catalog can be late on a cold start. Fall back only
    // before changing anything, never overwrite a partial recovery snapshot.
    if (stage_ && !applied_ && !targetReady && elapsed_>=3000 && look_!=&wardrobe::classic) {
        if (diagnostics) log("Club wardrobe not resident, requesting the classic set.");
        select(wardrobe::classic);
        return Dress::Pending;
    }
    if (!targetReady || !backupReady) return Dress::Pending;
    if (stage_ && !applied_) {
        if (accessoryReady && !wardrobe::wearing(target_,necklace_.item())) target_.push_back(necklace_);
        // The player could have changed clothes while the models streamed.
        if (before_!=*worn) return end(Dress::Failed);
        Save backup{save.messages,actor_.model,before_,save.language};
        if (!services.store(generation_,backup)) return end(Dress::SaveFailed);
        save=std::move(backup);
    }
    // Avoid touching unsupported categories. On recovery only remove items
    // added by this mod, even when the player loaded another wardrobe preset.
    std::vector<u32> remove;
    std::vector<Piece> wear;
    for (auto it=worn->rbegin();it!=worn->rend();++it) {
        const u32 item=it->item();
        if ((stage_ || wardrobe::stageItem(item)) && !wardrobe::wearing(target_,item))
            remove.push_back(item);
    }
    for (const auto& part:target_) {
        if (std::none_of(worn->begin(),worn->end(),[&](const Piece& item) {
            return item.key==part.key && item.variant==part.variant;
        })) wear.push_back(part);
    }
    const int result=api.apply(actor_,*worn,wear,remove);
    if (result!=AE2_OK) {
        if (result==AE2_BUSY || result==AE2_LOADING) return Dress::Pending;
        if (diagnostics) log("Wardrobe request rejected, result="+std::to_string(result));
        // Never retry a stale comparison using a different snapshot on entry.
        // A failed or partial write retains the already persisted street outfit.
        return end(Dress::Failed);
    }
    applied_=true;
    ++tries_;
    if (diagnostics) {
        traceAt_=0;
        log("Wardrobe applied #"+std::to_string(tries_)+" after "+std::to_string(elapsed_)+" ms");
    }
    next_=elapsed_+750;
    return Dress::Pending;
}
bool Wardrobe::layer(const provider::Client& api,Person actor,bool wear) const {
    if (!alive(actor)) return false;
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
