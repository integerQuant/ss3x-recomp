#include "rendering/startup/initial_wrappers.h"
#include "rendering/buffers/buffer_group_storage.h"
#include "scene/mesh/strip_producer.h"
/* 1C6770..1C67E5. The source's four intermediate SDK stream-cache wrappers
 * have no native consumer: typed draws admit their actual CPU backing and
 * own separate Vulkan copies. Group and instance owners remain real. */
void ssx3_renderer_initialize_resource_wrappers(struct ssx3_renderer *r)
{
 ssx3_renderer_buffer_group_storage_initialize(r);
 ssx3_renderer_mesh_strip_instances_initialize(r);
}
