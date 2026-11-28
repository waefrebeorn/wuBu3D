/* wuapi.c — the host layer: a stable C ABI and an embedded Lua host over the C11 engine.

The engine itself is included as a single translation unit (stb-style) rather than linked as objects,
so every static helper is available here without changing wu3d.c and without duplicating a line of it.

    gcc -O3 -march=native -std=c11 -o wu3d_host wuapi.c /tmp/lua-5.4.7/src/liblua.a -lm -ldl

The ABI below is deliberately plain C — only int, float, char* and void* — because that is exactly what
a .NET P/Invoke declaration can bind to:

    [DllImport("wu3d")] static extern IntPtr wu_new(int w, int h);
    [DllImport("wu3d")] static extern IntPtr wu_prim(IntPtr e, string kind, string name, ...);

No structs cross the boundary, no callbacks take function pointers from the managed side, and every
string is a NUL-terminated const char*. Anything richer belongs in a wrapper, not in the ABI.
*/

#define WU3D_NO_MAIN
#include "wu3d.c"

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

/* ---------------------------------------------------------------- context */

#define MAX_LIGHTS 8

typedef struct {
    Scene scene;
    int w, h;
    int lights;
    V3 lpos[MAX_LIGHTS];
    float lint[MAX_LIGHTS];
    float fogd, fogh;
    V3 fogc;
} Wu;

static Wu *wu_new(int w, int h)
{
    Wu *e = (Wu *)calloc(1, sizeof(Wu));
    if (!e) return NULL;
    e->w = w; e->h = h;
    e->scene.root = node_new("world", v3(0, 0, 0));
    e->fogc = v3(0.42f, 0.48f, 0.58f);
    return e;
}

static void wu_free(Wu *e)
{
    if (!e) return;
    node_free(e->scene.root);
    free(e);
}

static Node *wu_node(Wu *e, const char *name)
{
    return node_find(e->scene.root, name);
}

static void wu_light(Wu *e, float x, float y, float z, float intensity)
{
    if (e->lights >= MAX_LIGHTS) return;
    e->lpos[e->lights] = v3(x, y, z);
    e->lint[e->lights] = intensity;
    e->lights++;
}

static void wu_fog(Wu *e, float density, float height, float r, float g, float b)
{
    e->fogd = density; e->fogh = height; e->fogc = v3(r, g, b);
}

/* kind: "box" "sphere" "capsule" "cone" "torus" "lathe"
   a,b,c are the three shape parameters per kind; colour is 0..255 per channel.
   Returns 1 on success, 0 on unknown kind or a missing node name. */
static int wu_prim(Wu *e, const char *kind, const char *name, float x, float y, float z,
                   float a, float b, float c, int r, int g, int bl)
{
    if (!e || !kind || !name) return 0;
    Node *n = node_new(name, v3(x, y, z));
    n->has_mesh = 1;
    uint8_t cr = (uint8_t)(r < 0 ? 0 : (r > 255 ? 255 : r));
    uint8_t cg = (uint8_t)(g < 0 ? 0 : (g > 255 ? 255 : g));
    uint8_t cb = (uint8_t)(bl < 0 ? 0 : (bl > 255 ? 255 : bl));
    if (strcmp(kind, "box") == 0) {
        mk_box(&n->mesh, v3(0, 0, 0), v3(a, b, c), cr, cg, cb);
    } else if (strcmp(kind, "sphere") == 0) {
        mk_sphere(&n->mesh, v3(0, 0, 0), a, (int)b, (int)c, cr, cg, cb);
    } else if (strcmp(kind, "capsule") == 0) {
        mk_capsule(&n->mesh, v3(0, 0, 0), a, b, (int)c, 6, cr, cg, cb);
    } else if (strcmp(kind, "cone") == 0) {
        mk_cone(&n->mesh, v3(0, 0, 0), a, b, c, 16, cr, cg, cb);
    } else if (strcmp(kind, "torus") == 0) {
        mk_torus(&n->mesh, v3(0, 0, 0), a, b, (int)c, 10, cr, cg, cb);
    } else if (strcmp(kind, "lathe") == 0) {
        float prof[10] = {0.0f, 0.0f, a, 0.05f, b, 0.40f, c, 0.62f, b * 0.7f, 0.70f};
        mk_lathe(&n->mesh, v3(0, 0, 0), prof, 5, 16, cr, cg, cb);
    } else {
        node_free(n);
        return 0;
    }
    node_add(e->scene.root, n);
    return 1;
}

static int wu_parent(Wu *e, const char *child, const char *parent)
{
    Node *c = wu_node(e, child), *p = wu_node(e, parent);
    if (!c || !p) return 0;
    /* detach from the root list, then attach */
    Node **pp = &e->scene.root->child;
    while (*pp && *pp != c) pp = &(*pp)->sibling;
    if (*pp == c) *pp = c->sibling;
    node_add(p, c);
    return 1;
}

static int wu_set_pos(Wu *e, const char *name, float x, float y, float z)
{
    Node *n = wu_node(e, name);
    if (!n) return 0;
    n->pos = v3(x, y, z);
    return 1;
}

static int wu_set_rot(Wu *e, const char *name, float radians)
{
    Node *n = wu_node(e, name);
    if (!n) return 0;
    n->rot_y = radians;
    return 1;
}

static int wu_set_scale(Wu *e, const char *name, float s)
{
    Node *n = wu_node(e, name);
    if (!n) return 0;
    n->scale = s;
    return 1;
}

static int wu_set_visible(Wu *e, const char *name, int v)
{
    Node *n = wu_node(e, name);
    if (!n) return 0;
    n->visible = v ? 1 : 0;
    return 1;
}

static float wu_get_x(Wu *e, const char *name)
{
    Node *n = wu_node(e, name);
    return n ? n->world.m[3] : 0.0f;
}

static float wu_get_y(Wu *e, const char *name)
{
    Node *n = wu_node(e, name);
    return n ? n->world.m[7] : 0.0f;
}

/* render one frame through the engine and write it as PPM. Returns pixels covered, or -1. */
static int wu_render_ppm(Wu *e, const char *path, float ex, float ey, float ez,
                         float tx, float ty, float tz, float fov)
{
    if (!e || !path) return -1;
    Frame f;
    memset(&f, 0, sizeof(f));
    f.w = e->w; f.h = e->h;
    f.rgb = (uint8_t *)malloc((size_t)f.w * f.h * 3);
    f.zb = (float *)malloc((size_t)f.w * f.h * sizeof(float));
    f.nbuf = (float *)calloc((size_t)f.w * f.h * 3, sizeof(float));
    if (!f.rgb || !f.zb) { free(f.rgb); free(f.zb); return -1; }
    frame_clear(&f, 26, 30, 40);
    for (int i = 0; i < e->lights; ++i) { f.lights[i] = e->lpos[i]; f.lint[i] = e->lint[i]; }
    f.fogd = e->fogd; f.fogh = e->fogh; f.fogc = e->fogc;

    scene_update(&e->scene);
    Cam cam = cam_make(v3(ex, ey, ez), v3(tx, ty, tz), fov, f.w, f.h);
    draw_scene(&f, &cam, e->scene.root);
    write_ppm(path, &f);

    int covered = 0;
    for (int i = 0; i < f.w * f.h; ++i) covered += f.zb[i] < 1e30f;
    free(f.rgb); free(f.zb); free(f.nbuf);
    return covered;
}

/* ---------------------------------------------------------------- lua host */

static Wu *g_lua_engine;

static Wu *check_wu(lua_State *L)
{
    if (!g_lua_engine) luaL_error(L, "engine not attached");
    return g_lua_engine;
}

static int l_prim(lua_State *L)
{
    Wu *e = check_wu(L);
    const char *kind = luaL_checkstring(L, 1);
    const char *name = luaL_checkstring(L, 2);
    float x = (float)luaL_optnumber(L, 3, 0), y = (float)luaL_optnumber(L, 4, 0),
          z = (float)luaL_optnumber(L, 5, 0);
    float a = (float)luaL_optnumber(L, 6, 0.5), b = (float)luaL_optnumber(L, 7, 0.5),
          c = (float)luaL_optnumber(L, 8, 0.5);
    int r = (int)luaL_optinteger(L, 9, 180), g = (int)luaL_optinteger(L, 10, 180),
        bl = (int)luaL_optinteger(L, 11, 190);
    lua_pushboolean(L, wu_prim(e, kind, name, x, y, z, a, b, c, r, g, bl));
    return 1;
}

static int l_pos(lua_State *L)
{
    Wu *e = check_wu(L);
    lua_pushboolean(L, wu_set_pos(e, luaL_checkstring(L, 1), (float)luaL_checknumber(L, 2),
                                  (float)luaL_checknumber(L, 3), (float)luaL_checknumber(L, 4)));
    return 1;
}

static int l_rot(lua_State *L)
{
    Wu *e = check_wu(L);
    lua_pushboolean(L, wu_set_rot(e, luaL_checkstring(L, 1), (float)luaL_checknumber(L, 2)));
    return 1;
}

static int l_scale(lua_State *L)
{
    Wu *e = check_wu(L);
    lua_pushboolean(L, wu_set_scale(e, luaL_checkstring(L, 1), (float)luaL_checknumber(L, 2)));
    return 1;
}

static int l_hide(lua_State *L)
{
    Wu *e = check_wu(L);
    lua_pushboolean(L, wu_set_visible(e, luaL_checkstring(L, 1), lua_toboolean(L, 2)));
    return 1;
}

static int l_parent(lua_State *L)
{
    Wu *e = check_wu(L);
    lua_pushboolean(L, wu_parent(e, luaL_checkstring(L, 1), luaL_checkstring(L, 2)));
    return 1;
}

static int l_light(lua_State *L)
{
    Wu *e = check_wu(L);
    wu_light(e, (float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2),
             (float)luaL_checknumber(L, 3), (float)luaL_optnumber(L, 4, 8.0));
    return 0;
}

static int l_fog(lua_State *L)
{
    Wu *e = check_wu(L);
    wu_fog(e, (float)luaL_checknumber(L, 1), (float)luaL_optnumber(L, 2, 0.0),
           (float)luaL_optnumber(L, 3, 0.42), (float)luaL_optnumber(L, 4, 0.48),
           (float)luaL_optnumber(L, 5, 0.58));
    return 0;
}

static int l_x(lua_State *L)
{
    lua_pushnumber(L, wu_get_x(check_wu(L), luaL_checkstring(L, 1)));
    return 1;
}

static int l_y(lua_State *L)
{
    lua_pushnumber(L, wu_get_y(check_wu(L), luaL_checkstring(L, 1)));
    return 1;
}

static int l_count(lua_State *L)
{
    Wu *e = check_wu(L);
    int n = 0;
    for (Node *c = e->scene.root->child; c; c = c->sibling) n++;
    lua_pushinteger(L, n);
    return 1;
}

static const luaL_Reg g_wu_funcs[] = {
    {"prim", l_prim}, {"pos", l_pos}, {"rot", l_rot}, {"scale", l_scale},
    {"hide", l_hide}, {"parent", l_parent}, {"light", l_light}, {"fog", l_fog},
    {"x", l_x}, {"y", l_y}, {"count", l_count}, {NULL, NULL}
};

/* run a script from a string. Returns 1 on success; on failure the message is copied into err. */
static int wu_run_lua(Wu *e, const char *source, char *err, int errlen)
{
    lua_State *L = luaL_newstate();
    if (!L) { if (err) snprintf(err, (size_t)errlen, "lua state"); return 0; }
    luaL_openlibs(L);
    g_lua_engine = e;
    lua_newtable(L);
    luaL_setfuncs(L, g_wu_funcs, 0);
    lua_setglobal(L, "wu");
    int rc = luaL_loadbuffer(L, source, strlen(source), "script") || lua_pcall(L, 0, 0, 0);
    if (rc != 0) {
        if (err) snprintf(err, (size_t)errlen, "%s", lua_tostring(L, -1) ? lua_tostring(L, -1) : "error");
        lua_close(L);
        g_lua_engine = NULL;
        return 0;
    }
    lua_close(L);
    g_lua_engine = NULL;
    return 1;
}

static int wu_run_file(Wu *e, const char *path, char *err, int errlen)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) { if (err) snprintf(err, (size_t)errlen, "cannot open %s", path); return 0; }
    fseek(fp, 0, SEEK_END);
    long n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)n + 1);
    if (!buf) { fclose(fp); return 0; }
    size_t got = fread(buf, 1, (size_t)n, fp);
    buf[got] = 0;
    fclose(fp);
    int ok = wu_run_lua(e, buf, err, errlen);
    free(buf);
    return ok;
}

/* ---------------------------------------------------------------- tests */

static int g_script_ok;

static void test_lua(void)
{
    Wu *e = wu_new(64, 64);
    CHECK(e != NULL, "host: engine context created");

    char err[256] = {0};
    const char *src =
        "wu.light(2.0, 4.0, 2.5, 20.0)\n"
        "wu.fog(0.01, 0.05, 0.4, 0.45, 0.55)\n"
        "wu.prim('box', 'body', 0, 1.0, -2.0, 0.3, 0.35, 0.2, 210, 90, 70)\n"
        "wu.prim('sphere', 'head', 0, 1.62, -2.0, 0.3, 18, 12, 238, 206, 176)\n"
        "wu.parent('head', 'body')\n"
        /* offset the head FORWARD in z, not straight up: a Y rotation cannot move a point that lies
           on the Y axis, so the first version tested nothing */
        "wu.pos('head', 0, 0.62, 0.8)\n"
        "wu.prim('capsule', 'leg', -0.12, 0.66, -2.0, 0.095, 0.30, 12, 70, 84, 120)\n"
        "wu.rot('body', 0.5)\n"
        "wu.scale('body', 1.0)\n"
        "wu.hide('leg', false)\n";

    g_script_ok = wu_run_lua(e, src, err, sizeof(err));
    CHECK(g_script_ok, "lua: script runs -> %s", g_script_ok ? "ok" : err);

    scene_update(&e->scene);
    Node *body = wu_node(e, "body");
    Node *head = wu_node(e, "head");
    CHECK(body && head, "lua: nodes exist after script");
    CHECK(fabsf(body->rot_y - 0.5f) < 1e-6f, "lua: rotation applied -> %.3f", body ? body->rot_y : -1.0f);
    /* head is parented to a body rotated 0.5 rad: its world x must move, not stay at 0 */
    float hx = head ? head->world.m[3] : 0.0f;
    CHECK(fabsf(hx) > 0.2f, "lua: parenting composes through the script -> head x %.3f", hx);
    CHECK(e->lights == 1, "lua: light registered -> %d", e->lights);
    CHECK(e->fogd > 0.0f, "lua: fog registered -> %.3f", e->fogd);

    int covered = wu_render_ppm(e, "/tmp/wu3d_script.ppm", 0.1f, 1.4f, 1.6f, 0.0f, 1.0f, -2.0f, 46.0f);
    CHECK(covered > 200, "lua: frame renders from scripted scene -> %d px", covered);

    char err2[256] = {0};
    int bad = wu_run_lua(e, "this is not lua", err2, sizeof(err2));
    CHECK(!bad && err2[0] != 0, "lua: syntax error reported, not a crash -> %s", err2[0] ? err2 : "no message");

    const char *runtime_err =
        "wu.prim('box', 'x', 0,0,0, 1,1,1, 10,10,10)\n"
        "error('deliberate')\n";
    char err3[256] = {0};
    int bad2 = wu_run_lua(e, runtime_err, err3, sizeof(err3));
    CHECK(!bad2 && strstr(err3, "deliberate") != NULL, "lua: runtime error surfaces -> %s", err3);

    wu_free(e);
}

static void test_abi(void)
{
    /* the ABI is what a .NET P/Invoke stub binds to: only int/float/char* and void*, no structs */
    Wu *e = wu_new(32, 32);
    int ok = wu_prim(e, "box", "a", 0, 1, 0, 0.5f, 0.5f, 0.5f, 200, 200, 200);
    CHECK(ok == 1, "abi: prim returns 1");
    int bad = wu_prim(e, "nonsense", "b", 0, 0, 0, 1, 1, 1, 0, 0, 0);
    CHECK(bad == 0, "abi: unknown kind returns 0, no leak");
    CHECK(wu_set_pos(e, "a", 1.5f, 0.0f, 0.0f) == 1, "abi: set_pos returns 1");
    scene_update(&e->scene);
    CHECK(fabsf(wu_get_x(e, "a") - 1.5f) < 1e-6f, "abi: get_x reads back -> %.3f", wu_get_x(e, "a"));
    CHECK(wu_set_pos(e, "missing", 0, 0, 0) == 0, "abi: missing node returns 0");
    wu_free(e);
}

int main(int argc, char **argv)
{
    printf("wu3d host — C11 engine + embedded Lua %s.%s\n", LUA_VERSION_MAJOR, LUA_VERSION_MINOR);
    test_lua();
    test_abi();
    if (argc > 1) {                       /* wu3d_host script.lua out.ppm */
        Wu *e = wu_new(540, 960);
        char err[256] = {0};
        if (!wu_run_file(e, argv[1], err, sizeof(err))) {
            fprintf(stderr, "script error: %s\n", err);
            wu_free(e);
            return 1;
        }
        const char *out = argc > 2 ? argv[2] : "/tmp/wu3d_script.ppm";
        int cov = wu_render_ppm(e, out, 0.15f, 1.35f, 2.6f, 0.0f, 0.95f, -2.4f, 46.0f);
        printf("script %s -> %s (%d px)\n", argv[1], out, cov);
        wu_free(e);
    }
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
