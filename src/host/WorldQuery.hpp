#pragma once

#include <vicehook/nativecaller.h>
#include <vise_natives.hpp>
#include "core/Types.hpp"
#include <array>
#include <cmath>

// All accesses run on the VISE script fiber. The client needs world facts to
// decide who can be offered work. Scene mutations belong to Adult Enterprise.
namespace wi::host::nat {
namespace v = ::vise::natives;
using vh::invoke;
inline Ped playerPedId() { return invoke<Ped>(v::PLAYER::PLAYER_PED_ID); }
inline bool doesEntityExist(Ped p) { return p.valid() && invoke<bool>(v::ENTITY::DOES_ENTITY_EXIST,p); }
inline u64 getEntityModel(Ped p) { return p.valid()?invoke<u64>(v::ENTITY::GET_ENTITY_MODEL,p):0; }
inline Vector3 getEntityCoords(Ped p) { return p.valid()?invoke<Vector3>(v::ENTITY::GET_ENTITY_COORDS,p,true):Vector3{}; }
inline float getEntityHeading(Ped p) { return p.valid()?invoke<float>(v::ENTITY::GET_ENTITY_HEADING,p):0.f; }
inline bool isPedReadyToRender(Ped p) { return invoke<bool>(v::PED::IS_PED_READY_TO_RENDER,p); }
inline bool isPedAPlayer(Ped p) { return invoke<bool>(v::PED::IS_PED_A_PLAYER,p); }
inline bool isPedMale(Ped p) { return invoke<bool>(v::PED::IS_PED_MALE,p); }
inline bool isPedHuman(Ped p) { return invoke<bool>(v::PED::IS_PED_HUMAN,p); }
inline bool isPedDeadOrDying(Ped p) { return invoke<bool>(v::PED::IS_PED_DEAD_OR_DYING,p,true); }
inline bool isCinematicCamRendering() { return invoke<bool>(v::CAMERA::IS_CINEMATIC_CAM_RENDERING); }

// The model allowlist and the age gate in AE are independent of this sanity
// check. Never classify a model as an adult on height alone.
inline bool adultCustomer(Ped p,u64 model) {
    if (!model || !doesEntityExist(p) || getEntityModel(p)!=model ||
        !invoke<bool>(v::ENTITY::IS_ENTITY_A_PED,p) || !isPedHuman(p) ||
        isPedAPlayer(p) || isPedDeadOrDying(p)) return false;
    if (!nativeExists(v::MISC::GET_MODEL_DIMENSIONS)) return false;
    alignas(16) Vector3 low{},high{};
    invoke<void>(v::MISC::GET_MODEL_DIMENSIONS,model,&low,&high);
    const float height=high.z-low.z;
    return std::isfinite(height) && height>=1.42f;
}

// GET_PED_NEARBY_PEDS returns a VM-owned array (count in cell 2, 2 cells
// per ped from cell 5). Copy it before another native can replace the list.
inline size_t copyNearby(const u64* array,std::array<Ped,512>& dest) noexcept {
    if (!array) return 0;
    __try {
        const auto count=array[2];
        if (count>dest.size()) return 0;
        if (count) std::memcpy(dest.data(),array+5,count*sizeof(Ped));
        return static_cast<size_t>(count);
    } __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
template<class Visit> void forEachNearbyPed(Ped center,Visit visit) {
    if (!center.valid()) return;
    alignas(16) u64 view[8]{};
    invoke<void>(v::PED::GET_PED_NEARBY_PEDS,center,view,-1);
    std::array<Ped,512> snapshot{};
    const auto count=copyNearby(reinterpret_cast<const u64*>(view[0]),snapshot);
    for (size_t i=0;i<count;++i) if (snapshot[i].valid()) visit(snapshot[i]);
}
}
