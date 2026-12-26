/* Vita: items of fixed blended geometry (see gstored.h); for callers outside the driver. */
#ifndef GL_VITA_ITEMS_H
#define GL_VITA_ITEMS_H
typedef struct vita_transparent_item {
    unsigned short group;   /* index of its prepared group */
    unsigned short enabled; /* 0: not drawn */
    unsigned first_index;   /* its first index within the group's indices */
    unsigned index_count;
    float centre[3];        /* of its vertices, in model space: its depth for sorting */
    float radius;           /* of its bounding sphere around the centre: view culling */
    int user;               /* the caller's */
} vita_transparent_item;
void StoredGLSetTransparentItems(void* self, vita_transparent_item* items, int count);
/* A large model in fixed world space: its groups are view-culled one by one. */
void StoredGLSetGroupCulling(void* self);
#endif
