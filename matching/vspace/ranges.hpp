#pragma once
namespace AVS {
namespace VSpace {
struct Entity;

// An empty list may have two null endpoints. The two destinations differ:
// raw storage during list growth, an existing array for script contacts.
int entityDistance(Entity **begin, Entity **end);
void uninitializedCopyEntities(Entity **begin, Entity **end, Entity **out);
void copyContacts(Entity **begin, Entity **end, Entity **out);
} // namespace VSpace
} // namespace AVS
