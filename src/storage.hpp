#pragma once
#include <array>
#include <bitset>
#include <cstdint>
#include <vector>

namespace wd {

enum class StorageSite { Cell, Carry, Team };
enum class StorageKind { Food, Property, Supply, Wash, Garment, Gear, Trade, Find, Note, Operation };
enum class StorageAction { Enable, Move, MoveStack, Purchase, OrderCapacity, Eat };
constexpr int storageId(StorageKind kind,int item) {return int(kind)*65536+item;}
constexpr StorageKind storageKind(int id) {return StorageKind(id/65536);}
constexpr int storageItem(int id) {return id%65536;}
constexpr int storageCommand(StorageAction action,int item=0,int option=0) {
    return int(action)*16777216+option*1048576+item;
}
struct StoredItem {
    int id{}, condition{};
};
struct StorageState {
    bool enabled{};
    std::vector<StoredItem> carry, shared;
    std::bitset<32> fittingOrders;
    std::array<int,2> capacityTier{}, capacityOrders{};
    std::array<int,26> residentOrders{}, residentFittings{};
    int activeAssignment=-1;
    unsigned gymOrders{};
};
}
