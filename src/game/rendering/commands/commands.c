#include "scene/particles/track_draw.h"
#include "scene/particles/color_draw.h"
#include "rendering/geometry/point_draw.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/textures/texture_table.h"
#include "frontend/scenes/scene_lifetime.h"
#include <string.h>
#include <errno.h>

/* One quad command. The pool owns it until its bank is safe to reuse. */
static void execute_quad(struct ssx3_command *base, struct ssx3_renderer *r)
{
    struct ssx3_quad_command *command = (struct ssx3_quad_command *)base;
    if (r->native_error) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active = 0;
        if (!ssx3_renderer_reset_derived_state(r)) goto failed;
    }
    /* Original signed remainder must not be silently turned into unsigned.
     * Negative bank selection needs its real owner/lifetime reconstructed. */
    int32_t bank = r->frame_number % 3;
    if (bank < 0) goto failed;
    if (!ssx3_renderer_submit_screen_quad(r,command->first_vertex))
        goto failed;
    return;
failed:
    ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_quad_command_ops = { execute_quad };

/* Glyph objects form their own next chain; it is independent of equal-state
 * command-record chaining. Vertex indices and mode retain their game widths. */
static void execute_glyphs(struct ssx3_command *base, struct ssx3_renderer *r)
{
    struct ssx3_glyph_command *command = (struct ssx3_glyph_command *)base;
    static const float zero[4] = {0, 0, 0, 0};
    if (r->native_error) return;
    memcpy(r->primitive_parameters,zero,sizeof r->primitive_parameters);
    unsigned mode = command->mode != 0;
    if (!mode && (r->globals->glyph_disable_flags & 2u)) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active = 0;
        if (!mode && !ssx3_renderer_reset_derived_state(r)) goto failed;
    }
    if (mode) {
        memcpy(r->special_first_rows,r->glyph_constants,sizeof r->special_first_rows);
        memcpy(r->special_final_rows,r->glyph_constants+4,sizeof r->special_final_rows);
        r->alternate_transform_active = 1;
    }
    do {
        if (!ssx3_renderer_submit_glyph(r,
                (uint32_t)(int32_t)command->first_vertex,4,mode)) goto failed;
        command = command->next;
    } while (command);
    return;
failed:
    ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_glyph_command_ops = { execute_glyphs };

static void execute_clear(struct ssx3_command *base, struct ssx3_renderer *r)
{
    const struct ssx3_clear_command *command = (const struct ssx3_clear_command *)base;
    uint8_t rgba[4];
    if (r->native_error) return;
    ssx3_native_game_color(command->color, rgba);
    if (!ssx3_renderer_clear(r, rgba, 1.0f, 0)) ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_clear_command_ops = { execute_clear };

static void execute_texture_target(struct ssx3_command *base, struct ssx3_renderer *r)
{
    struct ssx3_target_command *command = (struct ssx3_target_command *)base;
    if (r->native_error) return;
    VkColorComponentFlags all = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    if (!ssx3_renderer_set_color_write(r, all) ||
        !ssx3_renderer_bind_texture_target(r, command->captured_target?command->captured_target->image:*command->texture_slot)) goto failed;
    return;
failed:
    ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_texture_target_command_ops = { execute_texture_target };

static void execute_default_target(struct ssx3_command *base, struct ssx3_renderer *r)
{
    (void)base;
    if (r->native_error) return;
    VkColorComponentFlags rgb = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                VK_COLOR_COMPONENT_B_BIT;
    if (!ssx3_renderer_set_color_write(r, rgb) ||
        !ssx3_renderer_set_targets(r, r->default_color_target, r->default_depth_target))
        ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_default_target_command_ops = { execute_default_target };

/* 1CD310: linked line-strip objects share stream and programs. */
static void execute_lines(struct ssx3_command *base, struct ssx3_renderer *r)
{
    struct ssx3_line_command *command = (struct ssx3_line_command *)base;
    if (r->native_error) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active = 0;
        if (!ssx3_renderer_reset_derived_state(r)) goto failed;
    }
    while (command) {
        if (!ssx3_renderer_submit_stream(r,command->first_vertex,command->vertex_count,
                                          VK_PRIMITIVE_TOPOLOGY_LINE_STRIP,0)) goto failed;
        command = command->next;
    }
    return;
failed:
    ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_line_command_ops = { execute_lines };

/* 1CD210: one state and stream bind, followed by its command-object chain. */
static void execute_strip_chain(struct ssx3_command *base, struct ssx3_renderer *r)
{
    struct ssx3_strip_chain_command *command = (struct ssx3_strip_chain_command *)base;
    static const float zero[4] = {0, 0, 0, 0};
    if (r->native_error || (r->globals->strip_disable_flags & 2u)) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active = 0;
        if (!ssx3_renderer_reset_derived_state(r)) goto failed;
    }
    float constant[4] = {
        ssx3_native_original_mul_f32(r->first_transform[10], command->scale),
        command->scale, 0, 0
    };
    memcpy(r->primitive_parameters,constant,sizeof r->primitive_parameters);
    unsigned textured = r->current.texture_id[0] >= 0;
    do {
        if (!ssx3_renderer_submit_stream(r,command->first_vertex,command->count,
                                          VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,textured)) goto failed;
        command = command->next;
    } while (command);
    memcpy(r->primitive_parameters,zero,sizeof r->primitive_parameters);
    return;
failed:
    ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_strip_chain_command_ops = { execute_strip_chain };

/* 1CC6E0: three admitted native buffer slices, one indexed triangle strip, then restore
 * all three renderer-owned stream slots. No game-visible reference is added. */
static void execute_indexed_strip(struct ssx3_command *base, struct ssx3_renderer *r)
{
    const struct ssx3_indexed_strip_command *command =
        (const struct ssx3_indexed_strip_command *)base;
    if (r->native_error) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active = 0;
        if (!ssx3_renderer_reset_derived_state(r)) goto failed;
    }
    float constant[4] = {
        ssx3_native_original_mul_f32(r->first_transform[10], command->scale),
        command->scale, 0, 0
    };
    memcpy(r->primitive_parameters,constant,sizeof r->primitive_parameters);
    if (!ssx3_renderer_submit_indexed_strip(r,command)) goto failed;
    return;
failed:
    ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_indexed_strip_command_ops = { execute_indexed_strip };

/* 1CC7C0: batch constants, frame-owned stream and 256 quad vertices. Vulkan
 * quad expansion is owned by the native draw operation and must preserve the
 * original winding and submitted vertex order. */
static void execute_quad_batch(struct ssx3_command *base, struct ssx3_renderer *r)
{
    const struct ssx3_quad_batch_command *command = (const struct ssx3_quad_batch_command *)base;
    if (r->native_error) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active = 0;
        if (!ssx3_renderer_reset_derived_state(r)) goto failed;
    }
    if (!ssx3_renderer_submit_sphere(r,command)) goto failed;
    return;
failed:
    ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_quad_batch_command_ops = { execute_quad_batch };

/* 1CCF20: the queued command owns its captures; the live mesh, selected
 * palette and texture table remain owned by their actual renderer actors. */
/* Take a native operation loan at each original live command-mesh load.
 * The source actor holds the command-pool slot during this straight-line
 * acquisition; reentrant calls can then replace its payload safely. */
static int mesh_command_load(struct ssx3_mesh_draw_command *command,
 struct ssx3_menu_scene_lifetime **loan,struct ssx3_native_mesh **mesh)
{
 struct ssx3_menu_scene_lifetime *owner=command->scene_owner;
 if(!owner||!ssx3_menu_scene_lifetime_retain_existing(owner))return 0;
 struct ssx3_native_mesh *value=command->mesh;
 if(!value||value->lifetime!=owner){ssx3_menu_scene_lifetime_release(&owner);return 0;}
 *loan=owner;*mesh=value;return 1;
}
static void execute_mesh_draw(struct ssx3_command *base,struct ssx3_renderer *r)
{
    struct ssx3_mesh_draw_command *command=(struct ssx3_mesh_draw_command *)base;
    struct ssx3_menu_scene_lifetime *first_loan=NULL,*morph_loan=NULL,*part_loan=NULL;
    struct ssx3_native_mesh *mesh;
    const struct ssx3_native_stream *first,*morph;
    const struct ssx3_mesh_part *part;
    size_t stride;
    if (r->native_error) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active=0;
    }
    memcpy(r->special_final_rows,r->transposed_final,sizeof r->special_final_rows);
    /* 1CCF51, 1CCF63 and 1CCF8C reload the actual command separately. */
    if(!mesh_command_load(command,&first_loan,&mesh))goto failed;
    first=mesh->first_stream;
    if(!mesh_command_load(command,&morph_loan,&mesh))goto failed;
    if(mesh->morph.active>1)goto failed;
    morph=command->morph_snapshot?ssx3_mesh_morph_snapshot_stream(command->morph_snapshot):mesh->second_stream[mesh->morph.active];
    stride=mesh->morph.target_count?12u:0u;
    uint32_t index=command->part_index;
    if(!mesh_command_load(command,&part_loan,&mesh))goto failed;
    if(mesh->part_count<0||index>=(uint32_t)mesh->part_count||!mesh->parts)goto failed;
    part=&mesh->parts[index];
    int32_t detail_selector=part->texture_selector[1];
    int32_t reflection_selector=part->texture_selector[2];
    int32_t base_selector=r->globals->mesh_base_texture_enabled?part->texture_selector[0]:0;
    if (!ssx3_renderer_bind_texture_selector(r,0,base_selector)) goto failed;
    int reflected=detail_selector!=-1 && reflection_selector!=-1;
    if (reflected) {
        int32_t detail=r->globals->mesh_detail_texture_enabled?detail_selector:0;
        if (!ssx3_renderer_bind_texture_selector(r,1,detail)) goto failed;
        int32_t reflection=r->globals->mesh_reflection_texture_enabled?reflection_selector:0;
        if (!ssx3_renderer_bind_texture_selector(r,2,reflection)) goto failed;
    }
    r->uploaded_lighting=command->lighting;
    r->uploaded_lighting_valid=1;
    if (!ssx3_renderer_submit_mesh(r,command,reflected,part,first,morph,stride)) goto failed;
    r->alternate_transform_active=1;
    goto done;
failed:
    ssx3_renderer_native_fail(r);
done:
    ssx3_menu_scene_lifetime_release(&part_loan);
    ssx3_menu_scene_lifetime_release(&morph_loan);
    ssx3_menu_scene_lifetime_release(&first_loan);
}
const struct ssx3_command_ops ssx3_mesh_draw_command_ops={execute_mesh_draw};

/* 1CC670: native mesh resources are admitted and owned before queuing. */
static void execute_mesh_strip(struct ssx3_command *base, struct ssx3_renderer *r)
{
    const struct ssx3_mesh_strip_command *command = (const struct ssx3_mesh_strip_command *)base;
    if (r->native_error || (r->globals->mesh_disable_flags & 2u)) return;
    if (!ssx3_renderer_submit_mesh_strip(r,command)) {
        ssx3_renderer_native_fail(r);
        return;
    }
    r->alternate_transform_active = 1;
}
const struct ssx3_command_ops ssx3_mesh_strip_command_ops = { execute_mesh_strip };

/* 1CC890 issues a real depth-pass query around a four-vertex strip. */
static void execute_occlusion(struct ssx3_command *base, struct ssx3_renderer *r)
{
    const struct ssx3_occlusion_command *command = (const struct ssx3_occlusion_command *)base;
    if (r->native_error) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active = 0;
        if (!ssx3_renderer_reset_derived_state(r)) goto failed;
    }
    if (!command->slot || !ssx3_renderer_set_color_write(r, VK_COLOR_COMPONENT_A_BIT)) goto failed;
    int ok=ssx3_renderer_submit_occlusion(r,command);
    /* The source restores RGB, rather than saving/restoring an arbitrary
     * incoming mask. Cleanup failures remain failures. */
    if (!ssx3_renderer_set_color_write(r, VK_COLOR_COMPONENT_R_BIT |
          VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT)) goto failed;
    if (!ok) goto failed;
    command->slot->state=2;
    return;
failed:
    ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_occlusion_command_ops = { execute_occlusion };

/* Shared geometry is resolved for the current frame even when this particular
 * draw is suppressed, as the original owner getter does. */
static void execute_geometry_chain(struct ssx3_command *base,struct ssx3_renderer *r)
{
    const struct ssx3_geometry_chain_command *c=(const struct ssx3_geometry_chain_command *)base;
    struct ssx3_native_grid_selection selection={0};
    int ok=1;
    if (r->native_error) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);r->alternate_transform_active=0;
        if (!ssx3_renderer_reset_derived_state(r)) {ssx3_renderer_native_fail(r);return;}
    }
    if (!ssx3_renderer_grid_resolve(r,&selection)) {ssx3_renderer_native_fail(r);return;}
    uint32_t byte_offset=c->range->first_vertex*36u;
    if (r->globals->grid_draw_enabled) {
        enum ssx3_grid_material material=c->mode?SSX3_GRID_ALTERNATE:SSX3_GRID_STANDARD;
        if (!ssx3_renderer_grid_bind(r,&selection,byte_offset,material,NULL)) ok=0;
        else {
            r->graphics->raster.blend_enabled=0;
            if (!ssx3_renderer_grid_draw(r,selection.geometry,c->grid_index)) ok=0;
            r->graphics->raster.blend_enabled=1;
        }
    }
    for (unsigned i=0;i<4;i++) r->current.texture_id[i]=INT16_MAX;
    /* Source clears the grid stream even on its disabled branch. */
    if (!ssx3_renderer_grid_unbind(r)) ok=0;
    if (!ok) ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_geometry_chain_command_ops={execute_geometry_chain};

static void execute_indexed_grid(struct ssx3_command *base,struct ssx3_renderer *r)
{
    const struct ssx3_indexed_grid_command *c=(const struct ssx3_indexed_grid_command *)base;
    struct ssx3_native_grid_selection selection={0};
    int ok=1;
    if (r->native_error) return;
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);r->alternate_transform_active=0;
        if (!ssx3_renderer_reset_derived_state(r)) {ssx3_renderer_native_fail(r);return;}
    }
    if (!ssx3_renderer_grid_resolve(r,&selection)) {ssx3_renderer_native_fail(r);return;}
    if (!ssx3_renderer_grid_bind(r,&selection,c->range->first_vertex*36u,
                                 SSX3_GRID_TRANSFORMED,c->transform)) ok=0;
    else if (!ssx3_renderer_grid_draw(r,selection.geometry,c->grid_index)) ok=0;
    if (!ssx3_renderer_grid_unbind(r)) ok=0;
    if (!ok) ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_indexed_grid_command_ops={execute_indexed_grid};

/* 1CD890: render the current capture image into a selected texture, then
 * restore the real default target and frame-present state. */
static void execute_fullscreen_blit(struct ssx3_command *base,struct ssx3_renderer *r)
{
    const struct ssx3_fullscreen_blit_command *c=(const struct ssx3_fullscreen_blit_command *)base;
    struct ssx3_graphics *g=r->graphics;
    if (r->native_error) return;
    /* Texture object lifetime and selector validity are established when the
     * command is admitted. A missing native object is a real owner failure. */
    if (!c->target || !r->capture_source||!g->default_width||!g->default_height) {ssx3_renderer_native_fail(r);return;}
    /* Source resolves the copied selector at execution. A removed/reused
     * selector is not replaced with the retained former native image. */
    if(c->target_selector>=2048u||r->textures.entry[c->target_selector]!=c->target){r->native_error=ENOTSUP;return;}
    struct ssx3_game_texture *target=c->target;
    if (!target->image) {ssx3_renderer_native_fail(r);return;}
    VkColorComponentFlags all=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|
                              VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
    VkColorComponentFlags rgb=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT;
    int bind_attempted=0;
    int ok=ssx3_renderer_set_color_write(r,all);
    if (ok) ok=ssx3_renderer_bind_texture_target(r,target->image);
    if (ok) {
        g->raster.address_u[0]=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        g->raster.address_v[0]=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        bind_attempted=1;ok=ssx3_graphics_bind_texture(g,0,r->capture_source);
    }
    if (ok) {
        struct ssx3_fullscreen_blit_vertex vertices[4];
        int32_t width,height;
        memcpy(&width,&target->width,sizeof width);memcpy(&height,&target->height,sizeof height);
        ssx3_native_fullscreen_blit_vertices(vertices,width,height);
        float u=ssx3_native_original_u32_f32(g->default_width),v=ssx3_native_original_u32_f32(g->default_height);
        vertices[1].u=vertices[3].u=u;vertices[2].v=vertices[3].v=v;
        ok=ssx3_renderer_submit_capture_blit(r,vertices);
    }
    if (bind_attempted && !ssx3_graphics_bind_texture(g,0,NULL)) ok=0;
    g->raster.address_u[0]=VK_SAMPLER_ADDRESS_MODE_REPEAT;
    g->raster.address_v[0]=VK_SAMPLER_ADDRESS_MODE_REPEAT;
    if (!ssx3_renderer_set_color_write(r,rgb)) ok=0;
    if (!ssx3_renderer_set_targets(r,r->default_color_target,r->default_depth_target)) ok=0;
    if (ok) r->skip_present_once=1;
    else ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_fullscreen_blit_command_ops={execute_fullscreen_blit};

/* 1CCDD0 mutates the queued snapshot before binding its live renderer stream.
 * The actual draw owner resolves the source backing and point-sprite pipeline. */
static void execute_wrapped_points(struct ssx3_command *base,struct ssx3_renderer *r)
{
    struct ssx3_wrapped_points_command *c=(struct ssx3_wrapped_points_command *)base;
    if (r->native_error) return;
    for (unsigned row=0;row<4;row++)
        for (unsigned col=row+1;col<4;col++) {
            float temporary=c->local_transform[row*4+col];
            c->local_transform[row*4+col]=c->local_transform[col*4+row];
            c->local_transform[col*4+row]=temporary;
        }
    c->lower_bound_size[3]=ssx3_native_original_mul_f32(
        r->globals->effect_size_scale,c->lower_bound_size[3]);
    struct ssx3_wrapped_point_operation operation;
    if (!ssx3_wrapped_point_begin(&operation,c)) {ssx3_renderer_native_fail(r);return;}
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active=0;
        if (!ssx3_renderer_reset_derived_state(r)) {ssx3_renderer_native_fail(r);return;}
    }
    if (!ssx3_renderer_submit_wrapped_points(r,&operation,c))ssx3_renderer_native_fail(r);
}
const struct ssx3_command_ops ssx3_wrapped_points_command_ops={execute_wrapped_points};

/* 1CC960 advances the command's own two phase components after every real
 * point draw. The graphics owner binds the shared stream and effect pipeline. */
static void execute_animated_points(struct ssx3_command *base,struct ssx3_renderer *r)
{
    struct ssx3_animated_points_command *c=(struct ssx3_animated_points_command *)base;
    if (r->native_error) return;
    struct ssx3_animated_point_operation operation;
    ssx3_animated_point_begin(&operation,c);
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active=0;
        if (!ssx3_renderer_reset_derived_state(r)) {ssx3_renderer_native_fail(r);return;}
    }
    uint32_t iteration=0;
    for (;;) {
        int32_t signed_iteration;
        memcpy(&signed_iteration,&iteration,sizeof signed_iteration);
        float current=ssx3_native_original_i32_f32(signed_iteration);
        if (ssx3_native_original_compare_f32(current,c->effect.color_scale[1])!=SSX3_NUM_LESS) break;
        if (!ssx3_renderer_submit_animated_points(r,&operation,c)) {ssx3_renderer_native_fail(r);return;}
        ++iteration;
        c->effect.time_control[0]=ssx3_native_original_add_f32(c->effect.time_control[0],c->effect.time_control[3]);
        c->effect.color_scale[3]=ssx3_native_original_add_f32(c->effect.color_scale[2],c->effect.color_scale[3]);
    }
}
const struct ssx3_command_ops ssx3_animated_points_command_ops={execute_animated_points};

/* 1CCB30 uploads its track data before restoring transforms, then updates
 * and reuploads the command-owned phase after each real draw. */
static void execute_animated_points_variant(struct ssx3_command *base,struct ssx3_renderer *r)
{
    struct ssx3_animated_points_variant_command *c=(struct ssx3_animated_points_variant_command *)base;
    if (r->native_error) return;
    if (c->track_variant==0) {
        struct ssx3_particle_track_operation operation;
        if (!ssx3_particle_track_begin(&operation,c)) {ssx3_renderer_native_fail(r);return;}
        if (r->alternate_transform_active) {
            ssx3_renderer_restore_standard_transform(r);
            r->alternate_transform_active=0;
            if (!ssx3_renderer_reset_derived_state(r)) {ssx3_renderer_native_fail(r);return;}
        }
        operation.point_count=c->point_count;
        uint32_t iteration=0;
        float current=0.0f;
        while (ssx3_native_original_compare_f32(current,c->effect.color_scale[1])==SSX3_NUM_LESS) {
            if (!ssx3_renderer_submit_particle_tracks(r,&operation)) {ssx3_renderer_native_fail(r);return;}
            c->effect.time_control[0]=ssx3_native_original_add_f32(c->effect.time_control[3],c->effect.time_control[0]);
            float phase=ssx3_native_original_add_f32(c->effect.color_scale[3],c->effect.color_scale[2]);
            c->effect.color_scale[3]=phase;
            float alpha=ssx3_native_original_mul_f32(phase,c->color_alpha_scale);
            ssx3_particle_track_refresh(&operation,c,alpha);
            ++iteration;int32_t signed_iteration;memcpy(&signed_iteration,&iteration,sizeof signed_iteration);
            current=ssx3_native_original_i32_f32(signed_iteration);
        }
        if(c->next)c->next->ops->execute(c->next,r);
        return;
    }
    struct ssx3_particle_color_operation operation;
    if (!ssx3_particle_color_begin(&operation,c)) {ssx3_renderer_native_fail(r);return;}
    if (r->alternate_transform_active) {
        ssx3_renderer_restore_standard_transform(r);
        r->alternate_transform_active=0;
        if (!ssx3_renderer_reset_derived_state(r)) {ssx3_renderer_native_fail(r);return;}
    }
    /* 1CCCC6 snapshots the draw count after the restore callback. */
    operation.point_count=c->point_count;
    uint32_t iteration=0;
    float current=0.0f;
    while (ssx3_native_original_compare_f32(current,c->effect.color_scale[1])==SSX3_NUM_LESS) {
        if (!ssx3_renderer_submit_particle_colors(r,&operation)) {ssx3_renderer_native_fail(r);return;}
        c->effect.time_control[0]=ssx3_native_original_add_f32(c->effect.time_control[3],c->effect.time_control[0]);
        float phase=ssx3_native_original_add_f32(c->effect.color_scale[3],c->effect.color_scale[2]);
        c->effect.color_scale[3]=phase;
        float alpha=ssx3_native_original_mul_f32(phase,c->color_alpha_scale);
        ssx3_particle_color_refresh(&operation,c,alpha);
        ++iteration;int32_t signed_iteration;memcpy(&signed_iteration,&iteration,sizeof signed_iteration);
        current=ssx3_native_original_i32_f32(signed_iteration);
    }
    if (c->next) c->next->ops->execute(c->next,r);
}
const struct ssx3_command_ops ssx3_animated_points_variant_command_ops={execute_animated_points_variant};
