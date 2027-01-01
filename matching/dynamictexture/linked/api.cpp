#include "interfaces.hpp"
namespace AVS
{
namespace DynamicTexture
{
Allocator *memoryService;
int screenWidth;
Application app;
DynamicTextureAPI::DynamicTextureAPI() : references(1)
{
}
} // namespace DynamicTexture
} // namespace AVS
