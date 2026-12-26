#ifndef GL_TRANSPARENCY_H
#define GL_TRANSPARENCY_H
/* drv.h supplies the private driver types. */
br_boolean GLQueueTransparent(br_renderer* renderer, br_geometry_stored* owner, const struct v11group* group, const shader_data_model* model);
void GLFlushTransparent(br_renderer* renderer);
#ifdef __vita__
/* The enabled, visible items of group group_index of an itemised stored model (vita_items), queued
 * to be drawn from the owner's own buffers. BR_FALSE: this state is not sorted; draw them now
 * (GLDrawTransparentItems). */
br_boolean GLQueueTransparentItems(br_renderer* renderer, br_geometry_stored* owner, int group_index, const gl_groupinfo* gi, const shader_data_model* model);
int GLTransparentItemsAnyVisible(br_geometry_stored* owner, int group_index, const shader_data_model* model);
void GLDrawTransparentItems(br_geometry_stored* owner, int group_index, const gl_groupinfo* gi);
#endif
void GLFreeTransparent(br_renderer* renderer);
void GLForgetTransparentGeometry(br_geometry_stored* owner);
#endif
