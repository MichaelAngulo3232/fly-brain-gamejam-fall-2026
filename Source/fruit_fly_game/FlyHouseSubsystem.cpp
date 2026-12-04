// FlyHouseSubsystem.cpp

#include "FlyHouseSubsystem.h"
#include "Engine/World.h"
#include "HouseDoor.h"
#include "HouseRoom.h"
#include "KitchenFridge.h"

namespace
{
    /** a fly this close to the doorway on its own side heads straight through to the other side */
    constexpr float HousePassRadius = 260.f;

    /** new or rescued flies end up at least this far from a wall's middle (houses without rooms) */
    constexpr float HouseWallClearance = 60.f;

    /** new flies stay at least this far inside their room's walls */
    constexpr float HouseRoomClearance = 120.f;

    /** a fly in a doorway within this far of a door goes through that door */
    constexpr float HouseDoorwayReach = 700.f;

    template <typename T>
    void HouseAdd(TArray<TWeakObjectPtr<T>>& List, T* Item)
    {
        List.RemoveAll([](const TWeakObjectPtr<T>& Old) { return !Old.IsValid(); });
        if (Item)
        {
            List.AddUnique(Item);
        }
    }
}

UFlyHouseSubsystem* UFlyHouseSubsystem::Get(const UObject* WorldContext)
{
    const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UFlyHouseSubsystem>() : nullptr;
}

void UFlyHouseSubsystem::AddDoor(AHouseDoor* Door) { HouseAdd(Doors, Door); }
void UFlyHouseSubsystem::AddRoom(AHouseRoom* Room) { HouseAdd(Rooms, Room); }
void UFlyHouseSubsystem::AddFridge(AKitchenFridge* Fridge) { HouseAdd(Fridges, Fridge); }

const AHouseRoom* UFlyHouseSubsystem::FindRoom(const FVector& Point) const
{
    for (const TWeakObjectPtr<AHouseRoom>& RoomPtr : Rooms)
    {
        const AHouseRoom* Room = RoomPtr.Get();
        if (Room && Room->Contains(Point))
        {
            return Room;
        }
    }
    return nullptr;
}

const AHouseDoor* UFlyHouseSubsystem::FirstDoorOnTheWay(FName From, FName To) const
{
    // breadth-first over the rooms, through open doors only, remembering which door each room was first reached by
    TMap<FName, const AHouseDoor*> ReachedBy;
    TArray<FName> Queue;
    ReachedBy.Add(From, nullptr);
    Queue.Add(From);
    for (int32 Next = 0; Next < Queue.Num(); ++Next)
    {
        const FName Here = Queue[Next];
        if (Here == To)
        {
            return ReachedBy.FindRef(Here);
        }
        for (const TWeakObjectPtr<AHouseDoor>& DoorPtr : Doors)
        {
            const AHouseDoor* Door = DoorPtr.Get();
            if (!Door || !Door->IsOpen())
            {
                continue;
            }
            FName Other = NAME_None;
            if (Door->GetBackRoom() == Here)
            {
                Other = Door->GetFrontRoom();
            }
            else if (Door->GetFrontRoom() == Here)
            {
                Other = Door->GetBackRoom();
            }
            if (Other.IsNone() || ReachedBy.Contains(Other))
            {
                continue;
            }
            const AHouseDoor* const* Before = ReachedBy.Find(Here);
            ReachedBy.Add(Other, (Before && *Before) ? *Before : Door);   // keep the very first door of the path
            Queue.Add(Other);
        }
    }
    return nullptr;
}

FVector UFlyHouseSubsystem::GetChaseSpot(const FVector& FlyLocation, const FVector& BananaLocation) const
{
    // the banana is shut in the fridge: wait right outside the door
    for (const TWeakObjectPtr<AKitchenFridge>& FridgePtr : Fridges)
    {
        const AKitchenFridge* Fridge = FridgePtr.Get();
        if (Fridge && Fridge->IsBananaHidden() && !Fridge->IsInside(FlyLocation))
        {
            return Fridge->GetHuddlePoint();
        }
    }
    return BananaLocation;
}

FVector UFlyHouseSubsystem::GetRouteStep(const FVector& From, const FVector& Goal) const
{
    if (Rooms.Num() > 0)
    {
        const AHouseRoom* FromRoom = FindRoom(From);
        const AHouseRoom* GoalRoom = FindRoom(Goal);
        if (FromRoom && GoalRoom)
        {
            if (FromRoom == GoalRoom)
            {
                return Goal;   // same room: straight there
            }
            const AHouseDoor* Door = FirstDoorOnTheWay(FromRoom->GetRoomName(), GoalRoom->GetRoomName());
            if (!Door)
            {
                return Goal;   // every way there is shut
            }
            // line up with the doorway on this side, then through to the other side
            const int32 NearSide = Door->GetBackRoom() == FromRoom->GetRoomName() ? -1 : 1;
            const FVector NearSpot = Door->GetPassPoint(NearSide);
            return FVector::DistSquared(From, NearSpot) < FMath::Square(HousePassRadius) ? Door->GetPassPoint(-NearSide) : NearSpot;
        }
        if (!FromRoom && GoalRoom)
        {
            // in a doorway: go through the nearest open door, out the side that leads to the goal
            const AHouseDoor* Nearest = nullptr;
            double NearestDistance = FMath::Square(HouseDoorwayReach);
            for (const TWeakObjectPtr<AHouseDoor>& DoorPtr : Doors)
            {
                const AHouseDoor* Door = DoorPtr.Get();
                if (Door && Door->IsOpen())
                {
                    const double Distance = FVector::DistSquared(From, Door->GetDoorwayCenter());
                    if (Distance < NearestDistance)
                    {
                        NearestDistance = Distance;
                        Nearest = Door;
                    }
                }
            }
            if (Nearest)
            {
                const FName GoalName = GoalRoom->GetRoomName();
                const AHouseDoor* ViaFront = FirstDoorOnTheWay(Nearest->GetFrontRoom(), GoalName);
                const bool bFrontLeadsThere = Nearest->GetFrontRoom() == GoalName
                    || (Nearest->GetBackRoom() != GoalName && ViaFront && ViaFront != Nearest);
                return Nearest->GetPassPoint(bFrontLeadsThere ? 1 : -1);
            }
        }
    }
    return GetRouteStepByWalls(From, Goal);
}

FVector UFlyHouseSubsystem::GetRouteStepByWalls(const FVector& From, const FVector& Goal) const
{
    for (const TWeakObjectPtr<AHouseDoor>& DoorPtr : Doors)
    {
        const AHouseDoor* Door = DoorPtr.Get();
        if (!Door || !Door->IsOpen())
        {
            continue;
        }
        const int32 FromSide = Door->GetSide(From);
        const int32 GoalSide = Door->GetSide(Goal);
        if (GoalSide == 0 || FromSide == GoalSide)
        {
            continue;
        }
        const FVector FarSide = Door->GetPassPoint(GoalSide);
        if (FromSide == 0)
        {
            return FarSide;
        }
        const FVector NearSide = Door->GetPassPoint(FromSide);
        return FVector::DistSquared(From, NearSide) < FMath::Square(HousePassRadius) ? FarSide : NearSide;
    }
    return Goal;
}

bool UFlyHouseSubsystem::CanReach(const FVector& FlyLocation, const AActor* Victim) const
{
    for (const TWeakObjectPtr<AKitchenFridge>& FridgePtr : Fridges)
    {
        const AKitchenFridge* Fridge = FridgePtr.Get();
        if (Fridge && Fridge->IsBananaHidden() && Fridge->GetHiddenBanana() == Victim && !Fridge->IsInside(FlyLocation))
        {
            return false;
        }
    }
    return true;
}

FVector UFlyHouseSubsystem::KeepOnSide(const FVector& Anchor, const FVector& Point) const
{
    // with rooms: keep it inside the anchor's room
    if (const AHouseRoom* Room = FindRoom(Anchor))
    {
        const FBox Inside = Room->GetBox().ExpandBy(-HouseRoomClearance);
        if (Inside.IsValid)
        {
            return FVector(FMath::Clamp(Point.X, Inside.Min.X, Inside.Max.X),
                           FMath::Clamp(Point.Y, Inside.Min.Y, Inside.Max.Y),
                           FMath::Clamp(Point.Z, Inside.Min.Z, Inside.Max.Z));
        }
    }

    // without: keep it on the anchor's side of every door's wall
    FVector Result = Point;
    for (const TWeakObjectPtr<AHouseDoor>& DoorPtr : Doors)
    {
        const AHouseDoor* Door = DoorPtr.Get();
        if (!Door)
        {
            continue;
        }
        const float HalfWall = Door->GetWallHalfThickness();
        const float AnchorDistance = Door->GetWallDistance(Anchor);
        if (FMath::Abs(AnchorDistance) <= HalfWall)
        {
            continue;
        }
        const float Side = AnchorDistance > 0.f ? 1.f : -1.f;
        const FVector Normal = Door->GetWallNormal();
        float PointDistance = Door->GetWallDistance(Result) * Side;
        if (PointDistance < 0.f)
        {
            Result -= Normal * Side * (2.f * PointDistance);
            PointDistance = -PointDistance;
        }
        const float Clearance = HalfWall + HouseWallClearance;
        if (PointDistance < Clearance)
        {
            Result += Normal * Side * (Clearance - PointDistance);
        }
    }
    return Result;
}

bool UFlyHouseSubsystem::FindRescueSpot(const FVector& From, const FVector& BananaLocation, FVector& OutSpot) const
{
    if (const AHouseRoom* Room = FindRoom(BananaLocation))
    {
        OutSpot = Room->GetRescueSpot();   // the middle of the banana's room
        return true;
    }
    for (const TWeakObjectPtr<AHouseDoor>& DoorPtr : Doors)
    {
        const AHouseDoor* Door = DoorPtr.Get();
        if (!Door || !Door->IsOpen())
        {
            continue;
        }
        const int32 BananaSide = Door->GetSide(BananaLocation);
        if (BananaSide != 0 && Door->GetSide(From) != BananaSide)
        {
            OutSpot = Door->GetPassPoint(BananaSide);
            return true;
        }
    }
    return false;
}
