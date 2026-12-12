#include "World.h"
#include <cmath>
namespace nova {
static int texForBox(Vec3 c, Vec3 s, float r, float g, float b){
    // 0.6 procedural texture assignment (ids match Renderer TexId)
    if(s.y<0.25f && (s.x>20||s.z>20)){ // ground / roads / sidewalks
        if(r>0.7f && g>0.6f && b<0.65f) return 9; // sand (0.8 beach)
        if(g>r && g>b) return 6; // grass
        if(r>0.55f) return 2;    // concrete sidewalk
        return 1;                // asphalt
    }
    if(g>r+0.08f && g>b+0.08f && s.y>0.8f) return 6; // tree canopy
    if(r>0.35f && g<0.3f && b<0.25f && s.y<1.2f) return 5; // roof-ish red-brown slabs
    if(std::abs(r-g)<0.06f && std::abs(g-b)<0.08f && r>0.45f) return 8; // grey metal
    if(r>0.4f && g>0.28f && b<0.35f) return 7; // wood crates/furniture
    if(s.y>2.5f) return ((int)(c.x+c.z)%2==0)?4:3; // building walls: plaster/brick alternate
    return 4;
}
void World::box(Vec3 c, Vec3 s, float r, float g, float b, bool col) {
    StaticBox sb; sb.center=c; sb.size=s; sb.color[0]=r; sb.color[1]=g; sb.color[2]=b; sb.color[3]=1; sb.collider=col;
    sb.tex=texForBox(c,s,r,g,b); sb.uvScale=std::max(1.0f, std::max(s.x,s.z)*0.35f);
    boxes.push_back(sb);
}
void World::boxR(Vec3 c, Vec3 s, float r, float g, float b, float rotX, float rotY, bool col) {
    StaticBox sb; sb.center=c; sb.size=s; sb.color[0]=r; sb.color[1]=g; sb.color[2]=b; sb.color[3]=1; sb.collider=col; sb.rotX=rotX; sb.rotY=rotY;
    sb.tex=5; sb.uvScale=std::max(1.0f, s.x*0.4f); // slanted slabs = roofs
    boxes.push_back(sb);
}
// 0.8: window glass that lights up warm at night (emissiveNight)
static void winBox(World& w, Vec3 c, Vec3 s){
    StaticBox sb; sb.center=c; sb.size=s; sb.color[0]=0.16f; sb.color[1]=0.28f; sb.color[2]=0.42f; sb.color[3]=1;
    sb.collider=false; sb.tex=0; sb.emissiveNight=0.95f;
    w.boxes.push_back(sb);
}
void World::addLoot(float x,float z,const char* n,int v,float w,int gw,int gh,int r,const char* ic){
    Loot l; l.pos={x,0.6f,z}; l.name=n; l.value=v; l.w=w; l.gw=gw; l.gh=gh; l.rarity=r; l.icon=ic; loots.push_back(l);
}
void World::building(float x, float z, float w, float d, float h, float r, float g, float b, bool withDoor, const char* name) {
    // 0.7 facade styles (procedural, proportions following Kenney City Kit / Quaternius
    // Downtown MegaKit CC0 references: storefront band + awning, parapet flat roofs for
    // commercial, pitched roofs for suburban, balconies/setbacks for apartments).
    // Colliders unchanged from 0.6 - all additions are non-collider decoration.
    int style = std::abs((int)(x*3.0f + z*7.0f)) % 6;
    float t = 0.3f;
    box({x, h/2, z - d/2}, {w, h, t}, r, g, b);
    box({x - w/2, h/2, z}, {t, h, d}, r*0.92f, g*0.92f, b*0.92f);
    box({x + w/2, h/2, z}, {t, h, d}, r*0.92f, g*0.92f, b*0.92f);
    float seg = (w - 1.1f) / 2;
    box({x - 0.55f - seg/2, h/2, z + d/2}, {seg, h, t}, r, g, b);
    box({x + 0.55f + seg/2, h/2, z + d/2}, {seg, h, t}, r, g, b);
    box({x, h - 0.4f, z + d/2}, {1.1f, h - 2.2f, t}, r, g, b);
    // roofs: pitched for suburban styles (0,4,5), flat parapet + rooftop gear for
    // commercial/apartment/warehouse styles (1,2,3) - Kenney City Kit Commercial look
    if (style==1||style==2||style==3) {
        box({x, h + 0.15f, z - d/2}, {w + 0.5f, 0.5f, 0.25f}, r*0.85f, g*0.85f, b*0.85f, false); // parapet
        box({x, h + 0.15f, z + d/2}, {w + 0.5f, 0.5f, 0.25f}, r*0.85f, g*0.85f, b*0.85f, false);
        box({x - w/2, h + 0.15f, z}, {0.25f, 0.5f, d + 0.5f}, r*0.85f, g*0.85f, b*0.85f, false);
        box({x + w/2, h + 0.15f, z}, {0.25f, 0.5f, d + 0.5f}, r*0.85f, g*0.85f, b*0.85f, false);
        box({x, h + 0.08f, z}, {w, 0.16f, d}, 0.35f, 0.35f, 0.37f, false); // roof deck
        box({x - w/4, h + 0.6f, z - d/4}, {1.6f, 0.9f, 1.2f}, 0.6f, 0.62f, 0.65f, false); // HVAC
        box({x + w/4, h + 0.45f, z + d/4}, {1.0f, 0.6f, 0.8f}, 0.55f, 0.57f, 0.6f, false); // vent
        if (style==2 && h>=6.0f) box({x, h + 1.1f, z - d/6}, {w*0.55f, 2.2f, d*0.5f}, r*0.95f, g*0.95f, b*0.95f, false); // setback upper floor
    } else {
        boxR({x, h + 0.85f, z - d/4 - 0.1f}, {w + 0.8f, 0.16f, d/2 + 0.9f}, 0.42f, 0.2f, 0.14f, 0.55f, 0);
        boxR({x, h + 0.85f, z + d/4 + 0.1f}, {w + 0.8f, 0.16f, d/2 + 0.9f}, 0.46f, 0.23f, 0.16f, -0.55f, 0);
        box({x + w/4, h + 1.5f, z}, {0.6f, 1.2f, 0.6f}, 0.5f, 0.45f, 0.42f, false); // chimney
    }
    box({x - w/3, h + 0.35f, z - d/3}, {0.9f, 0.5f, 0.7f}, 0.65f, 0.67f, 0.7f, false); // AC unit
    // 0.8 rooftop props: water tank (flat roofs), antenna mast, neon parapet trim (style 1)
    if (style==2||style==3) {
        float tx=x+w/4, tz=z+d/4;
        box({tx-0.5f, h+0.5f, tz-0.5f}, {0.12f,1.0f,0.12f}, 0.4f,0.4f,0.42f, false);
        box({tx+0.5f, h+0.5f, tz-0.5f}, {0.12f,1.0f,0.12f}, 0.4f,0.4f,0.42f, false);
        box({tx-0.5f, h+0.5f, tz+0.5f}, {0.12f,1.0f,0.12f}, 0.4f,0.4f,0.42f, false);
        box({tx+0.5f, h+0.5f, tz+0.5f}, {0.12f,1.0f,0.12f}, 0.4f,0.4f,0.42f, false);
        box({tx, h+1.55f, tz}, {1.5f,1.1f,1.5f}, 0.55f,0.42f,0.3f, false); // tank body
        boxR({tx, h+2.2f, tz}, {1.3f,0.25f,1.3f}, 0.45f,0.34f,0.24f, 0, 0.785f); // tank cap (diamond)
    }
    if (style==1||style==2) { // antenna mast + crossbars
        float ax=x-w/3, az=z-d/4;
        box({ax, h+1.6f, az}, {0.07f,3.2f,0.07f}, 0.3f,0.3f,0.33f, false);
        box({ax, h+2.6f, az}, {1.1f,0.06f,0.06f}, 0.3f,0.3f,0.33f, false);
        box({ax, h+2.1f, az}, {0.8f,0.06f,0.06f}, 0.3f,0.3f,0.33f, false);
        box({ax, h+3.25f, az}, {0.14f,0.14f,0.14f}, 1.0f,0.2f,0.2f, false);
        boxes.back().emissive=1.0f; boxes.back().tex=0; // red beacon
    }
    if (style==1) { // neon trim along front parapet (Vice City)
        box({x, h+0.42f, z+d/2+0.14f}, {w+0.5f,0.1f,0.06f}, 1.0f,0.18f,0.53f, false);
        boxes.back().emissive=1.1f; boxes.back().tex=0;
    }
    // windows: dark glass with light frames on front/back/side walls (0.8: glow warm at night)
    for (int wi = -1; wi <= 1; wi++) {
        if (wi == 0) continue;
        float wx = x + wi * w / 3.2f;
        winBox(*this, {wx, h * 0.58f, z + d/2 + 0.02f}, {1.15f, 1.15f, 0.08f});
        winBox(*this, {wx, h * 0.58f, z - d/2 - 0.02f}, {1.15f, 1.15f, 0.08f});
        box({wx, h * 0.58f + 0.62f, z + d/2 + 0.02f}, {1.3f, 0.1f, 0.1f}, 0.9f, 0.9f, 0.88f, false);
    }
    winBox(*this, {x - w/2 - 0.02f, h * 0.58f, z}, {0.08f, 1.15f, 1.15f});
    winBox(*this, {x + w/2 + 0.02f, h * 0.58f, z}, {0.08f, 1.15f, 1.15f});
    // 0.7 style extras (all non-collider)
    if (h >= 5.5f) { // second-floor windows for taller buildings
        for (int wi = -1; wi <= 1; wi++) {
            float wx = x + wi * w / 3.2f;
            winBox(*this, {wx, h * 0.82f, z + d/2 + 0.02f}, {1.05f, 1.05f, 0.08f});
            winBox(*this, {wx, h * 0.82f, z - d/2 - 0.02f}, {1.05f, 1.05f, 0.08f});
        }
    }
    if (style==1 || style==5) { // storefront: big glass panels + NEON sign band (0.8 Vice City)
        box({x - w/4, 1.15f, z + d/2 + 0.03f}, {w*0.32f, 1.9f, 0.07f}, 0.45f, 0.65f, 0.8f, false);
        boxes.back().emissiveNight=0.55f; // shop interior light at night
        box({x + w/4, 1.15f, z + d/2 + 0.03f}, {w*0.32f, 1.9f, 0.07f}, 0.45f, 0.65f, 0.8f, false);
        boxes.back().emissiveNight=0.55f;
        float sc[3] = {1.0f,0.18f,0.53f}; // neon pink
        if (style==5) { sc[0]=0.0f; sc[1]=0.9f; sc[2]=1.0f; } // neon cyan
        box({x, 3.05f, z + d/2 + 0.08f}, {w*0.85f, 0.65f, 0.14f}, sc[0], sc[1], sc[2], false); // sign band
        boxes.back().emissive=1.35f; boxes.back().tex=0;
        // vertical neon strips flanking the storefront
        box({x - w*0.44f, 1.9f, z + d/2 + 0.06f}, {0.12f, 3.4f, 0.1f}, sc[0], sc[1], sc[2], false);
        boxes.back().emissive=1.2f; boxes.back().tex=0;
        box({x + w*0.44f, 1.9f, z + d/2 + 0.06f}, {0.12f, 3.4f, 0.1f}, sc[0], sc[1], sc[2], false);
        boxes.back().emissive=1.2f; boxes.back().tex=0;
    }
    if (style==2) { // apartment balconies
        for (int wi = -1; wi <= 1; wi += 2) {
            float wx = x + wi * w / 3.2f;
            box({wx, h * 0.52f, z + d/2 + 0.45f}, {1.7f, 0.1f, 0.9f}, 0.6f, 0.58f, 0.55f, false); // slab
            box({wx, h * 0.52f + 0.4f, z + d/2 + 0.88f}, {1.7f, 0.7f, 0.05f}, 0.35f, 0.35f, 0.38f, false); // railing
        }
    }
    if (style==3) { // warehouse: roller door + vents
        box({x, 1.3f, z + d/2 + 0.04f}, {3.4f, 2.6f, 0.08f}, 0.55f, 0.57f, 0.6f, false);
        box({x - w/3, h - 0.8f, z + d/2 + 0.04f}, {0.9f, 0.7f, 0.07f}, 0.3f, 0.3f, 0.33f, false);
        box({x + w/3, h - 0.8f, z + d/2 + 0.04f}, {0.9f, 0.7f, 0.07f}, 0.3f, 0.3f, 0.33f, false);
    }
    if (style==4) { // suburban porch + garage
        box({x, 2.9f, z + d/2 + 0.8f}, {3.2f, 0.12f, 1.7f}, 0.45f, 0.3f, 0.18f, false); // porch roof
        box({x - 1.4f, 1.45f, z + d/2 + 1.55f}, {0.14f, 2.9f, 0.14f}, 0.5f, 0.42f, 0.3f, false);
        box({x + 1.4f, 1.45f, z + d/2 + 1.55f}, {0.14f, 2.9f, 0.14f}, 0.5f, 0.42f, 0.3f, false);
        box({x + w/2 + 1.6f, 1.1f, z}, {3.0f, 2.2f, d*0.6f}, r*0.9f, g*0.9f, b*0.9f, false); // garage (visual)
    }
    // door frame + sign board above door + step (0.8: sign glows)
    box({x, 2.45f, z + d/2 + 0.06f}, {1.7f, 0.5f, 0.12f}, 0.95f, 0.75f, 0.25f, false);
    boxes.back().emissive=0.65f; boxes.back().tex=0;
    // 0.6 detail: cornice strip, base trim, door awning (GTA-style storefronts)
    box({x, h - 0.12f, z + d/2 + 0.1f}, {w + 0.4f, 0.22f, 0.3f}, 0.92f, 0.9f, 0.85f, false);
    box({x, h - 0.12f, z - d/2 - 0.1f}, {w + 0.4f, 0.22f, 0.3f}, 0.92f, 0.9f, 0.85f, false);
    box({x, 0.28f, z + d/2 + 0.05f}, {w, 0.55f, 0.12f}, r*0.7f, g*0.7f, b*0.7f, false);
    boxR({x, 2.75f, z + d/2 + 0.55f}, {2.6f, 0.08f, 1.1f}, 0.75f, 0.25f, 0.2f, -0.35f, 0);
    winBox(*this, {x - w/2 - 0.05f, h*0.32f, z}, {0.1f, 0.9f, 0.9f});
    winBox(*this, {x + w/2 + 0.05f, h*0.32f, z}, {0.1f, 0.9f, 0.9f});
    box({x, 0.08f, z + d/2 + 0.5f}, {1.8f, 0.16f, 0.9f}, 0.6f, 0.58f, 0.55f, false);
    // interior counter + shelves
    box({x, 0.55f, z - d/2 + 1.3f}, {w * 0.55f, 1.1f, 0.7f}, 0.35f, 0.28f, 0.2f);
    box({x - w/4, 1.5f, z - d/2 + 0.5f}, {1.8f, 0.12f, 0.5f}, 0.5f, 0.4f, 0.28f, false);
    box({x + w/4, 1.5f, z - d/2 + 0.5f}, {1.8f, 0.12f, 0.5f}, 0.5f, 0.4f, 0.28f, false);
    box({x, 0.05f, z}, {w, 0.1f, d}, 0.55f, 0.45f, 0.35f, false);
    box({x - w/4, 0.45f, z - d/4}, {1.6f, 0.9f, 0.8f}, 0.5f, 0.38f, 0.24f);
    box({x + w/4, 0.4f, z - d/4}, {0.8f, 0.8f, 0.8f}, 0.7f, 0.55f, 0.3f);
    box({x, 0.35f, z + d/4}, {1.8f, 0.7f, 0.9f}, 0.45f, 0.35f, 0.55f); // sofa/bed
    if (withDoor) {
        Door dr; dr.hinge = {x - 0.55f, 0, z + d/2}; dr.name = name;
        doors.push_back(dr);
    }
}
void World::build() {
    boxes.clear(); doors.clear(); vehicles.clear(); peds.clear(); loots.clear(); shops.clear(); lamps.clear(); trafficLights.clear();
    box({0,-0.1f,0}, {140,0.2f,140}, 0.16f,0.3f,0.14f, false);
    box({0,0.01f,0}, {10,0.04f,140}, 0.12f,0.12f,0.13f, false);
    box({0,0.01f,0}, {140,0.04f,10}, 0.12f,0.12f,0.13f, false);
    box({-35,0.01f,0}, {7,0.04f,140}, 0.13f,0.13f,0.14f, false);
    box({35,0.01f,0}, {7,0.04f,140}, 0.13f,0.13f,0.14f, false);
    box({0,0.01f,-35}, {140,0.04f,7}, 0.13f,0.13f,0.14f, false);
    box({0,0.01f,35}, {140,0.04f,7}, 0.13f,0.13f,0.14f, false);
    for (int i = -6; i <= 6; i++) {
        box({0,0.04f,i*10.0f}, {0.3f,0.02f,3}, 0.9f,0.9f,0.85f, false);
        box({i*10.0f,0.04f,0}, {3,0.02f,0.3f}, 0.9f,0.9f,0.85f, false);
    }
    // sidewalks along main roads + crosswalks at center intersection
    box({-6.2f,0.05f,0}, {2.2f,0.08f,140}, 0.62f,0.62f,0.6f, false);
    box({6.2f,0.05f,0}, {2.2f,0.08f,140}, 0.62f,0.62f,0.6f, false);
    box({0,0.05f,-6.2f}, {140,0.08f,2.2f}, 0.62f,0.62f,0.6f, false);
    box({0,0.05f,6.2f}, {140,0.08f,2.2f}, 0.62f,0.62f,0.6f, false);
    for (int i = -2; i <= 2; i++) {
        box({i*1.6f,0.05f,-7.5f}, {0.9f,0.02f,2.4f}, 0.92f,0.92f,0.9f, false);
        box({i*1.6f,0.05f,7.5f}, {0.9f,0.02f,2.4f}, 0.92f,0.92f,0.9f, false);
        box({-7.5f,0.05f,i*1.6f}, {2.4f,0.02f,0.9f}, 0.92f,0.92f,0.9f, false);
        box({7.5f,0.05f,i*1.6f}, {2.4f,0.02f,0.9f}, 0.92f,0.92f,0.9f, false);
    }
    // traffic lights at center + side intersections (drawn dynamic in Renderer)
    trafficLights.push_back({5.5f,0,-5.5f}); trafficLights.push_back({-5.5f,0,5.5f});
    trafficLights.push_back({30.5f,0,-5.5f}); trafficLights.push_back({-30.5f,0,5.5f});
    // benches, trash bins, signs
    for (int i = 0; i < 8; i++) {
        float bx = -42 + i*12.0f, bz = (i%2? -8.5f : 8.5f);
        box({bx,0.45f,bz}, {2.0f,0.12f,0.6f}, 0.45f,0.32f,0.2f);
        box({bx,0.75f,bz + (i%2?0.3f:-0.3f)}, {2.0f,0.5f,0.1f}, 0.45f,0.32f,0.2f, false);
        box({bx+3,0.5f,bz}, {0.55f,1.0f,0.55f}, 0.25f,0.5f,0.3f);
    }
    for (int i = 0; i < 6; i++) { // hydrants + barriers (0.6 props)
        float hx = -40 + i*16.0f, hz = (i%2? 7.8f : -7.8f);
        box({hx,0.35f,hz}, {0.4f,0.7f,0.4f}, 0.85f,0.2f,0.15f);
        box({hx,0.78f,hz}, {0.28f,0.18f,0.28f}, 0.9f,0.85f,0.3f, false);
        box({hx+5,0.5f,hz}, {2.2f,0.7f,0.35f}, 0.9f,0.5f,0.15f);
        box({hx+5,0.85f,hz}, {2.2f,0.14f,0.38f}, 0.95f,0.95f,0.95f, false);
    }
    for (int i = 0; i < 6; i++) {
        float sx = -50 + i*20.0f, sz = (i%2? -9.5f : 9.5f);
        box({sx,1.4f,sz}, {0.12f,2.8f,0.12f}, 0.35f,0.35f,0.38f);
        box({sx,2.9f,sz}, {1.6f,0.7f,0.08f}, 0.15f,0.4f,0.75f, false);
    }
    // 0.7 street props density (Kenney City Kit Roads / Quaternius street props style):
    // bus stops, mailboxes, dumpsters, planters, curbs, side-intersection crosswalks
    for (int i = 0; i < 2; i++) { // bus stops
        float bx = i==0 ? -14.0f : 22.0f, bz = i==0 ? 8.2f : -8.2f;
        box({bx,1.25f,bz}, {0.1f,2.5f,0.1f}, 0.3f,0.3f,0.33f);
        box({bx+3.2f,1.25f,bz}, {0.1f,2.5f,0.1f}, 0.3f,0.3f,0.33f);
        box({bx+1.6f,2.55f,bz}, {3.8f,0.1f,1.3f}, 0.2f,0.45f,0.7f, false); // roof
        box({bx+1.6f,1.5f,bz+0.55f}, {3.4f,1.6f,0.05f}, 0.5f,0.7f,0.85f, false); // glass back
        box({bx+1.6f,0.45f,bz+0.2f}, {3.0f,0.1f,0.5f}, 0.45f,0.32f,0.2f); // bench
    }
    for (int i = 0; i < 6; i++) { // mailboxes + planters
        float mx = -44 + i*17.0f, mz = (i%2? -7.6f : 7.6f);
        box({mx,0.55f,mz}, {0.55f,1.1f,0.45f}, 0.15f,0.4f,0.75f);
        box({mx+4,0.3f,mz}, {1.2f,0.6f,0.6f}, 0.55f,0.4f,0.28f);
        box({mx+4,0.85f,mz}, {1.1f,0.5f,0.55f}, 0.2f,0.5f,0.22f, false); // shrub
    }
    for (int i = 0; i < 5; i++) { // dumpsters behind shops
        float dx = -30 + i*16.0f, dz = (i%2? -22.0f : 24.0f);
        box({dx,0.65f,dz}, {2.2f,1.3f,1.2f}, 0.22f,0.45f,0.3f);
        box({dx,1.35f,dz}, {2.25f,0.12f,1.25f}, 0.18f,0.38f,0.25f, false);
    }
    // curbs along main sidewalks (visual)
    box({-5.05f,0.09f,0}, {0.18f,0.12f,140}, 0.75f,0.75f,0.72f, false);
    box({5.05f,0.09f,0}, {0.18f,0.12f,140}, 0.75f,0.75f,0.72f, false);
    box({0,0.09f,-5.05f}, {140,0.12f,0.18f}, 0.75f,0.75f,0.72f, false);
    box({0,0.09f,5.05f}, {140,0.12f,0.18f}, 0.75f,0.75f,0.72f, false);
    // crosswalks at side intersections x=+-35, z=+-35
    for (int s = -1; s <= 1; s += 2) for (int i = -1; i <= 1; i++) {
        box({s*35.0f+i*1.7f,0.05f,-6.0f}, {0.9f,0.02f,2.2f}, 0.92f,0.92f,0.9f, false);
        box({s*35.0f+i*1.7f,0.05f,6.0f}, {0.9f,0.02f,2.2f}, 0.92f,0.92f,0.9f, false);
        box({-6.0f,0.05f,s*35.0f+i*1.7f}, {2.2f,0.02f,0.9f}, 0.92f,0.92f,0.9f, false);
        box({6.0f,0.05f,s*35.0f+i*1.7f}, {2.2f,0.02f,0.9f}, 0.92f,0.92f,0.9f, false);
    }
    building(-16,-16, 10,9, 4.5f, 0.75f,0.6f,0.45f, true, "民居");
    building(16,-16, 12,10, 6, 0.6f,0.65f,0.72f, true, "枪店");
    building(-16,16, 9,9, 4, 0.8f,0.7f,0.55f, true, "便利店");
    building(18,18, 14,11, 7, 0.55f,0.5f,0.6f, true, "公寓");
    building(-32,2, 10,14, 5, 0.7f,0.55f,0.4f, true, "诊所");
    building(32,-4, 11,9, 5.5f, 0.65f,0.6f,0.5f, true, "车行");
    building(2,-32, 13,10, 6.5f, 0.6f,0.55f,0.65f, true, "警局");
    building(-4,34, 10,10, 4.5f, 0.78f,0.62f,0.48f, true, "服装店");
    building(34,32, 18,14, 8, 0.5f,0.55f,0.6f, true, "仓库");
    building(-48,-32, 11,9, 5, 0.72f,0.58f,0.42f, true, "安全屋");
    building(48,20, 10,12, 5.5f, 0.62f,0.58f,0.66f, true, "药店");
    building(-20,-48, 12,9, 4.5f, 0.7f,0.64f,0.5f, true, "民居");
    // shop zones (in front of doors, z+ side)
    auto shop=[&](float x,float z,const char* t,const char* n){ ShopZone s; s.x=x; s.z=z; s.type=t; s.name=n; shops.push_back(s); };
    shop(16,-9.5f,"gun","枪店"); shop(-16,22.5f,"store","便利店"); shop(-32,10.5f,"clinic","诊所");
    shop(32,2.5f,"car","车行"); shop(-4,40.5f,"clothes","服装店"); shop(48,27.5f,"pharm","药店");
    shop(-48,-25.5f,"safe","安全屋"); shop(34,24.5f,"garage","车库·改车");
    for (int i = 0; i < 10; i++) {
        float x = -45 + (i * 37 % 90), z = -40 + (i * 53 % 80);
        if (std::abs(x) < 7 || std::abs(z) < 7) continue;
        box({x,0.6f,z}, {1.2f,1.2f,1.2f}, 0.62f,0.48f,0.3f);
        box({x,1.7f,z+0.2f}, {0.9f,0.9f,0.9f}, 0.55f,0.42f,0.26f);
    }
    for (int i = 0; i < 6; i++) {
        float x = -50 + i*19, z = (i%2? -26 : 26);
        box({x,1.3f,z}, {6,2.6f,2.4f}, 0.25f+0.1f*i, 0.45f, 0.55f);
    }
    for (int i = 0; i < 14; i++) {
        float x = -55 + (i * 29 % 110), z = -50 + (i * 41 % 100);
        if (std::abs(x) < 8 || std::abs(z) < 8) continue;
        box({x,1.2f,z}, {0.35f,2.4f,0.35f}, 0.4f,0.28f,0.16f);
        if (i % 3 == 0) { // pine: stacked shrinking tiers (0.7 variety)
            box({x,2.8f,z}, {2.4f,1.1f,2.4f}, 0.12f,0.4f,0.16f, false);
            box({x,3.8f,z}, {1.8f,1.0f,1.8f}, 0.14f,0.44f,0.18f, false);
            box({x,4.7f,z}, {1.2f,0.9f,1.2f}, 0.16f,0.48f,0.2f, false);
            box({x,5.5f,z}, {0.6f,0.8f,0.6f}, 0.18f,0.52f,0.22f, false);
        } else { // round canopy blobs
            box({x,3.4f,z}, {2.2f,2.2f,2.2f}, 0.15f,0.45f,0.18f, false);
            box({x+0.9f,2.8f,z+0.5f}, {1.5f,1.5f,1.5f}, 0.18f,0.5f,0.2f, false);
            box({x-0.8f,3.9f,z-0.4f}, {1.4f,1.4f,1.4f}, 0.13f,0.42f,0.16f, false);
            box({x+0.2f,4.4f,z}, {1.2f,1.1f,1.2f}, 0.2f,0.52f,0.22f, false);
        }
        box({x+6,2.2f,z+4}, {0.18f,4.4f,0.18f}, 0.3f,0.3f,0.32f);
        box({x+6,4.5f,z+4}, {0.5f,0.25f,0.5f}, 1.0f,0.95f,0.7f, false);
        lamps.push_back({x+6,4.5f,z+4});
    }
    // 0.8 Vice City: palm trees along main avenues + beach/coast strip at south edge.
    // Trunks are thin colliders; fronds/umbrellas are decoration. Spawn (0,16) stays clear.
    auto palm=[&](float x,float z,float lean){
        float px=x, pz=z;
        for(int s=0;s<4;s++){ // leaning segmented trunk
            box({px,0.65f+s*1.25f,pz}, {0.3f,1.35f,0.3f}, 0.42f,0.3f,0.18f);
            px+=lean*0.16f;
        }
        float topY=5.1f;
        for(int f=0;f<6;f++){ // fronds
            float a=f*1.047f;
            boxR({px+std::sin(a)*0.85f, topY, pz+std::cos(a)*0.85f}, {0.4f,0.06f,1.9f}, 0.12f,0.45f,0.2f, 0.55f, a);
        }
        box({px+0.18f,topY-0.25f,pz}, {0.22f,0.22f,0.22f}, 0.35f,0.26f,0.14f, false); // coconuts
        box({px-0.18f,topY-0.3f,pz+0.1f}, {0.2f,0.2f,0.2f}, 0.35f,0.26f,0.14f, false);
    };
    for(float z=-56; z<=56; z+=14){ if(std::abs(z)<9) continue; palm(-7.8f,z,1); palm(7.8f,z,-1); }
    for(float x=-56; x<=56; x+=14){ if(std::abs(x)<9) continue; palm(x,-7.8f,1); palm(x,7.8f,-1); }
    // beach: sand strip + water + foam line + umbrellas + palms (south edge, inside wall)
    box({0,0.03f,63.5f}, {140,0.06f,13}, 0.86f,0.76f,0.55f, false); // sand (TEX_SAND via texForBox)
    box({0,0.015f,67.9f}, {140,0.03f,4.2f}, 0.08f,0.32f,0.55f, false); // water
    boxes.back().emissive=0.3f; boxes.back().tex=0;
    box({0,0.04f,65.7f}, {140,0.02f,0.35f}, 0.95f,0.97f,1.0f, false); // foam line
    boxes.back().emissive=0.2f; boxes.back().tex=0;
    { float ux[4]={-30,-10,15,40}; float uc[4][3]={{1,0.18f,0.53f},{0,0.9f,1},{1,0.55f,0.25f},{0.95f,0.95f,0.95f}};
      for(int i=0;i<4;i++){
          box({ux[i],1.1f,61.5f}, {0.08f,2.2f,0.08f}, 0.6f,0.55f,0.5f);
          boxR({ux[i],2.25f,61.5f}, {2.3f,0.08f,2.3f}, uc[i][0],uc[i][1],uc[i][2], 0.18f, 0.4f);
          boxes.back().emissive=0.15f;
      } }
    palm(-45,60.5f,1); palm(5,60.5f,-1); palm(50,60.5f,1);
    box({0,1.5f,-70}, {140,3,1}, 0.4f,0.4f,0.42f);
    box({0,1.5f,70}, {140,3,1}, 0.4f,0.4f,0.42f);
    box({-70,1.5f,0}, {1,3,140}, 0.4f,0.4f,0.42f);
    box({70,1.5f,0}, {1,3,140}, 0.4f,0.4f,0.42f);
    // vehicles (merged from extraction_game: sedan/pickup/taxi/police/SUV by color+scale)
    auto addCar=[&](float x,float z,float yaw,const char* type,const char* name,float r,float g,float b,float ms,bool pol=false,bool traf=false){
        Vehicle v; v.pos={x,0,z}; v.yaw=yaw; v.type=type; v.name=name; v.color[0]=r;v.color[1]=g;v.color[2]=b;v.color[3]=1; v.maxSpeed=ms; v.police=pol; v.traffic=traf; vehicles.push_back(v);
    };
    addCar(8,10,0,"sedan","轿车",0.8f,0.2f,0.15f,22);
    addCar(-10,28,1.57f,"pickup","皮卡",0.25f,0.45f,0.7f,20);
    addCar(24,-8,3.14f,"taxi","出租车",0.95f,0.8f,0.2f,22);
    addCar(-28,-20,0.5f,"suv","SUV",0.3f,0.3f,0.35f,21);
    addCar(2,-26,1.57f,"police","警车",0.9f,0.9f,0.95f,26,true);
    addCar(12,24,0.3f,"moto","摩托车",0.85f,0.35f,0.1f,28);
    addCar(-14,-28,2.2f,"moto","摩托车",0.2f,0.2f,0.25f,28);
    addCar(-2,50,0,"sedan","轿车",0.2f,0.6f,0.3f,22,false,true);
    addCar(44,2,1.57f,"sedan","轿车",0.6f,0.6f,0.65f,22,false,true);
    policeCar.pos={2,0,-26}; policeCar.yaw=1.57f; policeCar.police=true; policeCar.type="police"; policeCar.name="警车";
    policeCar.color[0]=0.9f;policeCar.color[1]=0.9f;policeCar.color[2]=0.95f;policeCar.color[3]=1; policeCar.maxSpeed=27;
    // pedestrians: 8 civilians + 3 hostile
    for(int i=0;i<11;i++){
        Ped p; p.pos={-40.0f+i*8,0,-30.0f+(i*17%60)}; p.tx=p.pos.x; p.tz=p.pos.z;
        p.hostile = i>=8; p.hp = p.hostile?100:60;
        p.color[0]=0.4f+0.05f*i; p.color[1]=0.5f; p.color[2]=0.6f-0.03f*i;
        peds.push_back(p);
    }
    // loot inside buildings + crates
    addLoot(-16,-16,"显卡",8000,1,1,1,3,"🎮");
    addLoot(16,-16,"金条",12000,1,1,1,4,"🥇");
    addLoot(-16,16,"现金",2000,0.5f,1,1,1,"💵");
    addLoot(18,18,"加密U盘",15000,0.3f,1,1,4,"💾");
    addLoot(34,32,"军用物资",6000,3,2,2,2,"📦");
    addLoot(34,30,"医疗包",1200,1,1,1,1,"🩹");
    addLoot(2,-32,"弹药盒",900,1,1,1,1,"🔫");
    addLoot(-32,2,"医疗包",1200,1,1,1,1,"🩹");
    addLoot(32,-4,"工具箱",1500,2,2,1,1,"🧰");
    addLoot(-48,-32,"现金",1800,0.5f,1,1,0,"💵");
    addLoot(48,20,"名表",9000,0.4f,1,1,3,"⌚");
    addLoot(-4,34,"古董花瓶",11000,2,1,2,3,"🏺");
    addLoot(0,20,"废铁",300,2,1,1,0,"🔩");
    addLoot(10,-20,"废铁",300,2,1,1,0,"🔩");
    addLoot(-20,0,"饮料",100,0.5f,1,1,0,"🥤");
    addLoot(20,40,"罐头",150,0.5f,1,1,0,"🥫");
    drivingIdx=-1;
}
void World::update(float dt) {
    // 0.8.1: substep door swing (<=1/60 chunks) so a frame spike can't snap a door
    // panel through the player; player depenetration in stepBody then resolves any
    // overlap against the (now always-colliding) door AABB instead of clipping.
    {
        int n = std::max(1, std::min(8, (int)std::ceil(dt / (1.0f / 60.0f))));
        float sdt = dt / n;
        for (int i = 0; i < n; i++) for (auto& d : doors) d.update(sdt);
    }
    // traffic cars drive along roads (simple loop)
    for (size_t i=0;i<vehicles.size();i++){
        auto& v=vehicles[i];
        if(!v.traffic) continue;
        if((int)i==drivingIdx) continue;
        v.speed = 8.0f;
        v.pos.x += std::sin(v.yaw)*v.speed*dt;
        v.pos.z += std::cos(v.yaw)*v.speed*dt;
        if(v.pos.x>62||v.pos.x<-62||v.pos.z>62||v.pos.z<-62) v.yaw += 3.14159f;
        v.pos.x=clampf(v.pos.x,-64,64); v.pos.z=clampf(v.pos.z,-64,64);
        v.wheelRot += v.speed*dt*2.5f;
    }
}
std::vector<AABB> World::colliders(bool includeCar) const {
    std::vector<AABB> out;
    for (const auto& b : boxes) if (b.collider)
        out.push_back(AABB::fromCenterHalf(b.center, {b.size.x/2, b.size.y/2, b.size.z/2}));
    // 0.8.1: ALL doors collide at every angle (was: only |angle|<0.4, so a swinging
    // or open door panel had no collider and the player/camera clipped through it).
    // Door::box() is the AABB of the rotated panel, so an open door sits beside the
    // doorway and does not block passage.
    for (const auto& d : doors) out.push_back(d.box());
    if (includeCar) for (const auto& v: vehicles) out.push_back(v.box());
    return out;
}
Door* World::nearestDoor(Vec3 p, float maxDist) {
    Door* best = nullptr; float bd = maxDist;
    for (auto& d : doors) {
        float dx = d.hinge.x - p.x, dz = d.hinge.z - p.z;
        float dist = std::sqrt(dx*dx + dz*dz);
        if (dist < bd) { bd = dist; best = &d; }
    }
    return best;
}
int World::nearestVehicle(Vec3 p, float maxDist){
    int best=-1; float bd=maxDist;
    for(size_t i=0;i<vehicles.size();i++){
        float dx=vehicles[i].pos.x-p.x, dz=vehicles[i].pos.z-p.z;
        float d=std::sqrt(dx*dx+dz*dz);
        if(d<bd){bd=d;best=(int)i;}
    }
    return best;
}
int World::nearestLoot(Vec3 p, float maxDist){
    int best=-1; float bd=maxDist;
    for(size_t i=0;i<loots.size();i++){
        if(loots[i].taken) continue;
        float dx=loots[i].pos.x-p.x, dz=loots[i].pos.z-p.z;
        float d=std::sqrt(dx*dx+dz*dz);
        if(d<bd){bd=d;best=(int)i;}
    }
    return best;
}
int World::nearestShop(Vec3 p, float maxDist){
    int best=-1; float bd=maxDist;
    for(size_t i=0;i<shops.size();i++){
        float dx=shops[i].x-p.x, dz=shops[i].z-p.z;
        float d=std::sqrt(dx*dx+dz*dz);
        if(d<bd){bd=d;best=(int)i;}
    }
    return best;
}
void Vehicle::drive(float throttle, float steer, float brake, bool handbrake, float dt) {
    const float maxRev = -9.0f;
    speed += throttle * 9.0f * dt;
    speed -= speed * 0.6f * dt;
    if (brake > 0) speed -= (speed > 0 ? 14.0f : -6.0f) * brake * dt;
    if (handbrake) speed -= speed * 2.2f * dt;
    speed = clampf(speed, maxRev, maxSpeed);
    if (std::abs(speed) < 0.05f && throttle == 0) speed = 0;
    steerVis = steer * 0.5f;
    float turn = steer * clampf(speed / 6.0f, -1.0f, 1.0f) * (handbrake?1.8f:1.1f);
    yaw += turn * dt;
    pos.x += std::sin(yaw) * speed * dt;
    pos.z += std::cos(yaw) * speed * dt;
    wheelRot += speed * dt * 2.5f;
    pos.x = clampf(pos.x, -66, 66); pos.z = clampf(pos.z, -66, 66);
}
}
