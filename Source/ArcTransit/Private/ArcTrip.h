#pragma once
#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PhysicsVolume.h"
#include "FGCharacterPlayer.h"

namespace ATX {
struct FTrip {
    FVector Velocity=FVector::ZeroVector;
    double Duration=0, Height=0, RiseTime=0, FreeFallTime=0;
    // Relative altitude for the small map preview, including terminal fall speed.
    double Profile(double Fraction) const {
        if (Duration<=0) return 4.*Fraction*(1.-Fraction);
        const double T=Fraction*Duration-RiseTime;
        const double Q=FMath::Min(T,FreeFallTime);
        return FMath::Max(0.,1.-Q*(2.*T-Q)/(RiseTime*RiseTime));
    }
};
// Only an initial velocity. The native movement component handles the
// entire ride, including air control, falling, collisions and equipment.
inline FTrip Estimate(AFGCharacterPlayer* P,FVector Delta)
{
    FTrip R;
    Delta.Z=0;
    double D=Delta.Size();
    if(!P||D<2000.)return R;
    auto* Move=P->GetCharacterMovement();
    if(!Move)return R;
    const double G=FMath::Abs(Move->GetGravityZ());
    const auto* V=Move->GetPhysicsVolume();
    const double Limit=V?FMath::Abs(V->TerminalVelocity):4000.;
    if(G<1||Limit<1)return R;
    // Aim just inside the cradle's 65-degree travel. The native fall-speed
    // limit lengthens the descent, so solve for the rise at this pitch.
    // Keep long trips below the sky damage zone, even from elevated pads.
    constexpr double Slope=2.05; // tan(64 degrees)
    const double Headroom=FMath::Clamp(190000.-P->GetActorLocation().Z,100.,145000.);
    const double MaxRise=FMath::Min(Headroom,D*Slope*.25);
    const auto SetRise=[&](double Height){
        R.Height=Height;
        R.RiseTime=FMath::Sqrt(2.*Height/G);
        R.FreeFallTime=FMath::Min(R.RiseTime,Limit/G);
        R.Duration=R.RiseTime+R.FreeFallTime+
            FMath::Max(0.,Height-.5*G*R.FreeFallTime*R.FreeFallTime)/Limit;
    };
    SetRise(MaxRise);
    if(G*R.RiseTime*R.Duration>D*Slope+.01){
        double Low=0.,High=MaxRise;
        for(int i=0;i<14;++i){
            SetRise((Low+High)*.5);
            if(G*R.RiseTime*R.Duration>D*Slope)High=R.Height;
            else Low=R.Height;
        }
    }
    R.Velocity=Delta/R.Duration;
    R.Velocity.Z=R.RiseTime*G;
    return R;
}
}

