#include "World.h"
#include <cmath>
#include <algorithm>
namespace nova {
static int texForBox(Vec3 c, Vec3 s, float r, float g, float b){
    // 0.6 procedural texture assignment (ids match Renderer TexId)
    if(s.y<0.25f && (s.x>20||s.z>20)){ // ground / roads / sidewalks
        if(r>0.38f && r<0.55f && g>0.25f && g<0.42f && b<0.3f) return 10; // dirt (0.9 farm/fields)
        if(r>0.7f && g>0.6f && b<0.65f) return 9; // sand (0.8 beach)
        if(g>r && g>b) return 6; // grass
        if(r>0.55f) return 2;    // concrete sidewalk
        return 1;                // asphalt
    }
    if(g>r+0.08f && g>b+0.08f && s.y>0.8f) return 6; // tree canopy
    if(r>0.35f && g<0.3f && b<0.25f && s.y<1.2f) return 5; // roof-ish red-brown slabs
    if(std::abs(r-g)<0.06f && std::abs(g-b)<0.08f && r>0.45f) return 8; // grey metal
    if(r>0.4f && g>0.28f && b<0.35f) return 7; // wood crates/furniture
    if(s.y>2.5f){ int h=((int)(c.x*0.5f+c.z*0.5f)%3+3)%3; return h==0?4:(h==1?11:3); } // 0.9 walls: plaster / HK tile / brick
    return 4;
}
void World::box(Vec3 c, Vec3 s, float r, float g, float b, bool col) {
    StaticBox sb; sb.center=c; sb.size=s; sb.color[0]=r; sb.color[1]=g; sb.color[2]=b; sb.color[3]=1; sb.collider=col;
    sb.tex=texForBox(c,s,r,g,b); sb.uvScale=std::max(1.0f, std::max(s.x,s.z)*0.35f);
    // 0.9.4 material by texture family: asphalt gets puddle spec, concrete/walls rough
    if (sb.tex==1) sb.mat=3; else if (sb.tex==2||sb.tex==3||sb.tex==4||sb.tex==11) sb.mat=2;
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
    sb.collider=false; sb.tex=0; sb.emissiveNight=0.95f; sb.mat=1; // 0.9.4 glass material
    w.boxes.push_back(sb);
}
void World::addLoot(float x,float z,const char* n,int v,float w,int gw,int gh,int r,const char* ic){
    Loot l; l.pos={x,0.6f,z}; l.name=n; l.value=v; l.w=w; l.gw=gw; l.gh=gh; l.rarity=r; l.icon=ic; loots.push_back(l);
}
void World::building(float x, float z, float w, float d, float h, float r, float g, float b, bool withDoor, const char* name) {
    houseCount++; // 0.9.8: count every house/building object (arena reduction test)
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
        { Round tk; tk.kind=1; tk.pos={tx,h+1.55f,tz}; tk.scale={1.5f,1.1f,1.5f};
          tk.color[0]=0.55f; tk.color[1]=0.42f; tk.color[2]=0.3f; rounds.push_back(tk); } // 0.9.5 round water tank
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
    // windows: full floor/column grid (0.9.5 detail pass). Facade items sit
    // OUTSIDE the wall face (front wall outer surface is at +0.15): the old
    // +0.02 offsets embedded windows/frames inside the 0.3-thick walls, so
    // buildings read as plain beige boxes and intersecting faces shimmered.
    {
        int cols = std::max(2, (int)(w/2.6f));
        for (float fy=3.4f; fy<h-0.9f; fy+=2.9f) {
            for (int ci=0; ci<cols; ci++) {
                float wx = x - w/2 + (ci+0.5f)*(w/cols);
                winBox(*this, {wx, fy, z + d/2 + 0.20f}, {1.15f,1.3f,0.08f});
                winBox(*this, {wx, fy, z - d/2 - 0.20f}, {1.15f,1.3f,0.08f});
                box({wx, fy-0.7f, z+d/2+0.21f}, {1.3f,0.09f,0.12f}, 0.88f,0.88f,0.86f,false); // sill
                box({wx, fy+0.7f, z+d/2+0.21f}, {1.3f,0.09f,0.12f}, 0.88f,0.88f,0.86f,false); // lintel
                box({wx, fy, z+d/2+0.21f}, {0.06f,1.3f,0.09f}, 0.82f,0.82f,0.8f,false);      // mullion
                if ((ci+((int)fy))%2==0) { // AC outdoor unit under alternate windows
                    box({wx, fy-1.1f, z+d/2+0.34f}, {0.85f,0.58f,0.32f}, 0.78f,0.8f,0.82f,false);
                    box({wx, fy-1.1f, z+d/2+0.51f}, {0.6f,0.4f,0.02f}, 0.3f,0.32f,0.35f,false);
                }
            }
            winBox(*this, {x-w/2-0.20f, fy, z}, {0.08f,1.3f,1.15f});
            winBox(*this, {x+w/2+0.20f, fy, z}, {0.08f,1.3f,1.15f});
        }
    }
    if (style==1 || style==5) { // storefront: big glass panels + NEON sign band (0.8 Vice City)
        box({x - w/4, 1.15f, z + d/2 + 0.21f}, {w*0.32f, 1.9f, 0.07f}, 0.45f, 0.65f, 0.8f, false);
        boxes.back().emissiveNight=0.55f; // shop interior light at night
        box({x + w/4, 1.15f, z + d/2 + 0.21f}, {w*0.32f, 1.9f, 0.07f}, 0.45f, 0.65f, 0.8f, false);
        boxes.back().emissiveNight=0.55f;
        float sc[3] = {1.0f,0.18f,0.53f}; // neon pink
        if (style==5) { sc[0]=0.0f; sc[1]=0.9f; sc[2]=1.0f; } // neon cyan
        box({x, 3.05f, z + d/2 + 0.24f}, {w*0.85f, 0.65f, 0.14f}, sc[0], sc[1], sc[2], false); // sign band
        boxes.back().emissive=1.35f; boxes.back().tex=0;
        // vertical neon strips flanking the storefront
        box({x - w*0.44f, 1.9f, z + d/2 + 0.22f}, {0.12f, 3.4f, 0.1f}, sc[0], sc[1], sc[2], false);
        boxes.back().emissive=1.2f; boxes.back().tex=0;
        box({x + w*0.44f, 1.9f, z + d/2 + 0.22f}, {0.12f, 3.4f, 0.1f}, sc[0], sc[1], sc[2], false);
        boxes.back().emissive=1.2f; boxes.back().tex=0;
    }
    if (style!=1 && style!=5) { // 0.9.5: ground-floor shopfront glass on every style (HK tong-lau streets)
        box({x - w/4, 1.15f, z + d/2 + 0.21f}, {w*0.32f, 1.9f, 0.07f}, 0.45f, 0.65f, 0.8f, false);
        boxes.back().emissiveNight=0.4f;
        box({x + w/4, 1.15f, z + d/2 + 0.21f}, {w*0.32f, 1.9f, 0.07f}, 0.45f, 0.65f, 0.8f, false);
        boxes.back().emissiveNight=0.4f;
    }
    if (style==2) { // apartment balconies
        for (int wi = -1; wi <= 1; wi += 2) {
            float wx = x + wi * w / 3.2f;
            box({wx, h * 0.52f, z + d/2 + 0.45f}, {1.7f, 0.1f, 0.9f}, 0.6f, 0.58f, 0.55f, false); // slab
            box({wx, h * 0.52f + 0.4f, z + d/2 + 0.88f}, {1.7f, 0.7f, 0.05f}, 0.35f, 0.35f, 0.38f, false); // railing
            // 0.9.3: railing balusters + top rail + side rails + planter box
            box({wx, h * 0.52f + 0.78f, z + d/2 + 0.88f}, {1.74f, 0.06f, 0.08f}, 0.3f, 0.3f, 0.33f, false);
            for (int bi = -2; bi <= 2; bi++)
                box({wx + bi * 0.34f, h * 0.52f + 0.4f, z + d/2 + 0.88f}, {0.05f, 0.72f, 0.05f}, 0.3f, 0.3f, 0.33f, false);
            box({wx - 0.85f, h * 0.52f + 0.4f, z + d/2 + 0.45f}, {0.05f, 0.72f, 0.9f}, 0.35f, 0.35f, 0.38f, false);
            box({wx + 0.85f, h * 0.52f + 0.4f, z + d/2 + 0.45f}, {0.05f, 0.72f, 0.9f}, 0.35f, 0.35f, 0.38f, false);
            box({wx, h * 0.52f + 0.22f, z + d/2 + 0.7f}, {1.2f, 0.22f, 0.3f}, 0.45f, 0.32f, 0.2f, false); // planter
            box({wx, h * 0.52f + 0.42f, z + d/2 + 0.7f}, {1.1f, 0.2f, 0.26f}, 0.25f, 0.5f, 0.22f, false); // plants
        }
    }
    // 0.9.3 detail pass: storefront awning (styles 1/5), rooftop stair hut + pipes
    // (flat-roof styles), downpipe on the side wall. All non-collider decoration.
    if (style==1 || style==5) {
        boxR({x, 2.35f, z + d/2 + 0.75f}, {w*0.8f, 0.07f, 1.6f}, 0.8f, 0.3f, 0.25f, -0.38f, 0); // shop awning
        box({x - w*0.36f, 1.9f, z + d/2 + 1.35f}, {0.06f, 1.9f, 0.06f}, 0.3f, 0.3f, 0.33f, false); // awning posts
        box({x + w*0.36f, 1.9f, z + d/2 + 1.35f}, {0.06f, 1.9f, 0.06f}, 0.3f, 0.3f, 0.33f, false);
    }
    if (style==1||style==2||style==3) {
        box({x - w/4, h + 0.85f, z + d/5}, {1.8f, 1.7f, 1.6f}, r*0.88f, g*0.88f, b*0.88f, false); // rooftop stair hut
        box({x - w/4, h + 1.78f, z + d/5}, {2.0f, 0.12f, 1.8f}, 0.4f, 0.4f, 0.43f, false);          // hut cap
        box({x + w/3, h + 0.5f, z - d/5}, {0.18f, 1.0f, 0.18f}, 0.55f, 0.57f, 0.6f, false);        // vent pipe
        box({x + w/3, h + 1.05f, z - d/5}, {0.3f, 0.1f, 0.3f}, 0.45f, 0.47f, 0.5f, false);          // pipe cap
    }
    box({x + w/2 + 0.12f, h/2, z - d/4}, {0.12f, h, 0.12f}, 0.6f, 0.62f, 0.65f, false); // downpipe
    // 0.9.5 rounded front corners (visual cylinders; colliders unchanged)
    for (int cs=-1; cs<=1; cs+=2) {
        Round rc; rc.kind=1; rc.pos={x+cs*w/2, h/2, z+d/2}; rc.scale={0.7f,h,0.7f};
        rc.color[0]=r*0.92f; rc.color[1]=g*0.92f; rc.color[2]=b*0.92f; rounds.push_back(rc);
    }
    if (style==3) { // warehouse: roller door + vents
        box({x, 1.3f, z + d/2 + 0.20f}, {3.4f, 2.6f, 0.08f}, 0.55f, 0.57f, 0.6f, false);
        box({x - w/3, h - 0.8f, z + d/2 + 0.20f}, {0.9f, 0.7f, 0.07f}, 0.3f, 0.3f, 0.33f, false);
        box({x + w/3, h - 0.8f, z + d/2 + 0.20f}, {0.9f, 0.7f, 0.07f}, 0.3f, 0.3f, 0.33f, false);
    }
    if (style==4) { // suburban porch + garage
        box({x, 2.9f, z + d/2 + 0.8f}, {3.2f, 0.12f, 1.7f}, 0.45f, 0.3f, 0.18f, false); // porch roof
        box({x - 1.4f, 1.45f, z + d/2 + 1.55f}, {0.14f, 2.9f, 0.14f}, 0.5f, 0.42f, 0.3f, false);
        box({x + 1.4f, 1.45f, z + d/2 + 1.55f}, {0.14f, 2.9f, 0.14f}, 0.5f, 0.42f, 0.3f, false);
        box({x + w/2 + 1.6f, 1.1f, z}, {3.0f, 2.2f, d*0.6f}, r*0.9f, g*0.9f, b*0.9f, false); // garage (visual)
    }
    // door frame + sign board above door + step (0.8: sign glows)
    box({x, 2.45f, z + d/2 + 0.22f}, {1.7f, 0.5f, 0.12f}, 0.95f, 0.75f, 0.25f, false);
    boxes.back().emissive=0.65f; boxes.back().tex=0;
    // 0.6 detail: cornice strip, base trim, door awning (GTA-style storefronts)
    box({x, h - 0.12f, z + d/2 + 0.1f}, {w + 0.4f, 0.22f, 0.3f}, 0.92f, 0.9f, 0.85f, false);
    box({x, h - 0.12f, z - d/2 - 0.1f}, {w + 0.4f, 0.22f, 0.3f}, 0.92f, 0.9f, 0.85f, false);
    box({x, 0.28f, z + d/2 + 0.20f}, {w, 0.55f, 0.12f}, r*0.7f, g*0.7f, b*0.7f, false);
    boxR({x, 2.75f, z + d/2 + 0.55f}, {2.6f, 0.08f, 1.1f}, 0.75f, 0.25f, 0.2f, -0.35f, 0);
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
    houseCount=0;
    if (flatMode) buildFlat(); else if (arenaMode) buildArena(); else buildHongKong();
}
// 0.9.9 FLAT TEST WORLD （平地测试）: like Minecraft's first version — flat
// ground, nothing else. The real terrain is the voxel ground generated by
// Engine (bedrock/stone/dirt/grass, top at y=4); this only adds a visual
// backdrop plane just under the voxel top and invisible perimeter walls at
// the voxel edge (128x128m) so the player cannot walk off the world.
void World::buildFlat(){
    boxes.clear(); doors.clear(); vehicles.clear(); peds.clear(); loots.clear(); shops.clear(); lamps.clear(); trafficLights.clear();
    gulls.clear(); tosses.clear(); props.clear(); particles.clear(); decals.clear(); rounds.clear();
    boundsColliders.clear();
    box({0,3.94f,0},{400,0.1f,400},0.3f,0.48f,0.24f,false); // backdrop plane (top 3.99, under voxel top 4.0)
    // invisible perimeter at voxel edge +-64 (walls 0..70 tall)
    boundsColliders.push_back(AABB::fromCenterHalf({-64.5f,35,0},{0.5f,35,64}));
    boundsColliders.push_back(AABB::fromCenterHalf({ 64.5f,35,0},{0.5f,35,64}));
    boundsColliders.push_back(AABB::fromCenterHalf({0,35,-64.5f},{64,35,0.5f}));
    boundsColliders.push_back(AABB::fromCenterHalf({0,35, 64.5f},{64,35,0.5f}));
    chunks.keepActiveAt(0,0);
}
// 0.9.8 simple plain house: rectangular massing, flat roof, one door, two
// windows. No luxury dressing - user asked for simple houses only.
void World::simpleHouse(float x,float z,float w,float d,float h,float r,float g,float b,bool withDoor,const char* name){
    houseCount++;
    float t=0.3f;
    box({x,h/2,z-d/2},{w,h,t},r,g,b);
    box({x-w/2,h/2,z},{t,h,d},r*0.94f,g*0.94f,b*0.94f);
    box({x+w/2,h/2,z},{t,h,d},r*0.94f,g*0.94f,b*0.94f);
    float seg=(w-1.1f)/2;
    box({x-0.55f-seg/2,h/2,z+d/2},{seg,h,t},r,g,b);
    box({x+0.55f+seg/2,h/2,z+d/2},{seg,h,t},r,g,b);
    box({x,h-0.4f,z+d/2},{1.1f,h-2.2f,t},r,g,b);
    box({x,h+0.12f,z},{w+0.5f,0.24f,d+0.5f},0.45f,0.32f,0.24f,false); // flat roof slab
    winBox(*this,{x-w/4,1.7f,z+d/2+0.06f},{1.1f,1.0f,0.08f});
    winBox(*this,{x+w/4,1.7f,z+d/2+0.06f},{1.1f,1.0f,0.08f});
    winBox(*this,{x,1.7f,z-d/2-0.06f},{1.4f,1.0f,0.08f});
    if(withDoor){ Door dr; dr.hinge={x-0.55f,0,z+d/2}; dr.name=name; doors.push_back(dr); }
}
// 0.9.8 central building: enterable from both sides (doors on +-z), simple
// interior cover, flat roof deck reachable by exterior steps (0.5m rise each,
// inside the 0.65m step tolerance). Rectangular massing, rounded corners only.
void World::centralBuilding(){
    houseCount++;
    float W=18, D=14, H=7, t=0.35f;
    float r=0.72f,g=0.66f,b=0.58f;
    // side walls (x sides solid)
    box({-W/2,H/2,0},{t,H,D},r,g,b);
    box({ W/2,H/2,0},{t,H,D},r,g,b);
    // front/back walls with 2.2m door gaps centred
    for(int s=-1;s<=1;s+=2){
        float z=s*D/2, seg=(W-2.2f)/2;
        box({-1.1f-seg/2,H/2,z},{seg,H,t},r,g,b);
        box({ 1.1f+seg/2,H/2,z},{seg,H,t},r,g,b);
        box({0,H-0.6f,z},{2.2f,H-2.6f,t},r,g,b); // lintel above door
        Door dr; dr.hinge={-1.1f,0,z}; dr.width=2.2f; dr.height=2.6f; dr.name="中央楼大门"; doors.push_back(dr);
        winBox(*this,{-5.5f,3.4f,z+(s>0?0.2f:-0.2f)},{2.2f,1.6f,0.08f});
        winBox(*this,{ 5.5f,3.4f,z+(s>0?0.2f:-0.2f)},{2.2f,1.6f,0.08f});
        winBox(*this,{0,5.2f,z+(s>0?0.2f:-0.2f)},{3.2f,1.4f,0.08f});
    }
    // roof deck (collider, standable) + parapet
    box({0,H+0.15f,0},{W+0.6f,0.3f,D+0.6f},0.5f,0.48f,0.46f);
    box({0,H+0.75f,-D/2-0.15f},{W+0.6f,0.9f,0.25f},r*0.9f,g*0.9f,b*0.9f,false);
    box({0,H+0.75f, D/2+0.15f},{W+0.6f,0.9f,0.25f},r*0.9f,g*0.9f,b*0.9f,false);
    box({-W/2-0.15f,H+0.75f,0},{0.25f,0.9f,D+0.6f},r*0.9f,g*0.9f,b*0.9f,false);
    // east parapet leaves a gap where the stairs arrive
    box({W/2+0.15f,H+0.75f,-4.5f},{0.25f,0.9f,5.0f},r*0.9f,g*0.9f,b*0.9f,false);
    box({W/2+0.15f,H+0.75f, 4.5f},{0.25f,0.9f,5.0f},r*0.9f,g*0.9f,b*0.9f,false);
    // interior cover: crates + counter
    box({-4,0.6f,-2},{2.4f,1.2f,1.2f},0.55f,0.42f,0.3f);
    box({ 4,0.6f, 2},{2.4f,1.2f,1.2f},0.55f,0.42f,0.3f);
    box({ 4,0.6f,-3},{1.2f,1.2f,2.4f},0.5f,0.5f,0.52f);
    box({-4,0.6f, 3},{1.2f,1.2f,2.4f},0.5f,0.5f,0.52f);
    // exterior stairs on east side: 14 steps of 0.5m up to the roof deck (7.3m)
    for(int i=0;i<14;i++){
        float top=0.5f*(i+1);
        box({W/2+1.6f,top/2,-6.5f+i*1.0f},{2.6f,top,1.0f},0.6f,0.6f,0.58f);
    }
    // banner above the south door (plain coloured panel, no copied assets)
    box({0,4.6f,-D/2-0.25f},{6.0f,1.2f,0.15f},0.75f,0.25f,0.2f,false);
    box({0,4.6f, D/2+0.25f},{6.0f,1.2f,0.15f},0.2f,0.35f,0.75f,false);
}
// 0.9.8 ARENA "中央对掏场": Peace-Elite-style team-deathmatch layout (style
// concepts only, all original geometry): one central building, two symmetric
// spawn sides, mid-lane cover, only simple houses. Spawn view is open.
void World::buildArena(){
    boxes.clear(); doors.clear(); vehicles.clear(); peds.clear(); loots.clear(); shops.clear(); lamps.clear(); trafficLights.clear();
    gulls.clear(); tosses.clear(); props.clear(); particles.clear(); decals.clear(); rounds.clear();
    // ground: grass field + dirt centre lane + concrete base pads
    box({0,-0.1f,0},{160,0.2f,140},0.24f,0.42f,0.2f,false);
    box({0,0.02f,0},{24,0.06f,116},0.45f,0.34f,0.22f,false);          // dirt lane
    box({0,0.03f,-42},{44,0.07f,24},0.62f,0.62f,0.6f,false);          // A pad
    box({0,0.03f, 42},{44,0.07f,24},0.62f,0.62f,0.6f,false);          // B pad
    // perimeter walls (colliders)
    box({-60,1.5f,0},{1,3,112},0.58f,0.56f,0.54f);
    box({ 60,1.5f,0},{1,3,112},0.58f,0.56f,0.54f);
    box({0,1.5f,-55},{121,3,1},0.58f,0.56f,0.54f);
    box({0,1.5f, 55},{121,3,1},0.58f,0.56f,0.54f);
    // central building
    centralBuilding();
    // bases: 2 simple houses each side (cover only), doors facing centre lane
    simpleHouse(-14,-44,8,7,4,0.78f,0.7f,0.6f,true,"A队小屋");
    simpleHouse( 14,-44,8,7,4,0.78f,0.7f,0.6f,true,"A队小屋");
    simpleHouse(-14, 44,8,7,4,0.6f,0.68f,0.78f,true,"B队小屋");
    simpleHouse( 14, 44,8,7,4,0.6f,0.68f,0.78f,true,"B队小屋");
    // mid-lane cover, mirrored in z (symmetry checked by test_098)
    for(int s=-1;s<=1;s+=2){
        box({-8,0.55f,s*18.0f},{5,1.1f,0.6f},0.6f,0.6f,0.58f);           // low wall
        box({ 8,0.55f,s*18.0f},{5,1.1f,0.6f},0.6f,0.6f,0.58f);
        box({-16,0.5f,s*10.0f},{3.4f,1.0f,0.8f},0.62f,0.55f,0.4f);       // sandbag row
        box({ 16,0.5f,s*10.0f},{3.4f,1.0f,0.8f},0.62f,0.55f,0.4f);
        box({-20,0.6f,s*28.0f},{0.6f,1.2f,4.5f},0.55f,0.55f,0.57f);      // barrier
        box({ 20,0.6f,s*28.0f},{0.6f,1.2f,4.5f},0.55f,0.55f,0.57f);
        addProp(-4,s*24.0f,0); addProp(4,s*24.0f,0);                        // pushable crates
        addProp(-26,s*34.0f,1); addProp(26,s*34.0f,1);                      // bins
    }
    // 4 lamps only (0.9.7 fewer-lights rule kept)
    const float lp[4][2]={{-25,-25},{25,-25},{-25,25},{25,25}};
    for(auto& q: lp){ lamps.push_back({q[0],4.6f,q[1]}); box({q[0],2.3f,q[1]},{0.18f,4.6f,0.18f},0.35f,0.35f,0.38f,false); }
    // parked cars as cover (drivable, existing systems)
    { Vehicle v; v.pos={-30,0,0}; v.yaw=0.4f; v.color[0]=0.75f;v.color[1]=0.25f;v.color[2]=0.2f; vehicles.push_back(v); }
    { Vehicle v; v.pos={ 30,0,0}; v.yaw=-0.4f; v.color[0]=0.2f;v.color[1]=0.35f;v.color[2]=0.8f; vehicles.push_back(v); }
    policeCar.pos={-34,0,-42}; policeCar.yaw=1.2f; policeCar.police=true; policeCar.type="police"; policeCar.name="警车";
    // 0.9.8 shooting targets: blue-shirt blocky-man peds at B side + mid (team 1,
    // hostile so they can shoot back; shown when NPC toggle is ON - arena default
    // ON since 0.9.8, see SaveManager). Original procedural look, no copied assets.
    const float tp[6][2]={{-6,36},{6,36},{0,48},{-10,14},{10,14},{0,22}};
    for(int i=0;i<6;i++){ Ped p; p.pos={tp[i][0],0,tp[i][1]}; p.tx=tp[i][0]; p.tz=tp[i][1];
        p.hostile=true; p.team=1; p.steveStyle=true;
        p.color[0]=0.15f; p.color[1]=0.45f; p.color[2]=0.85f; // blue shirt
        peds.push_back(p); }
    // a couple of neutral wanderers near A (team 0)
    for(int i=0;i<2;i++){ Ped p; p.pos={i==0?-20.0f:20.0f,0,-30}; p.tx=p.pos.x; p.tz=p.pos.z;
        p.hostile=false; p.team=0; p.steveStyle=true;
        p.color[0]=0.2f; p.color[1]=0.6f; p.color[2]=0.75f; peds.push_back(p); }
    // loot: ammo/meds at centre + mid lanes
    addLoot(0,-12,"弹药箱",300,0.5f,2,1,0,"🧰");
    addLoot(0, 12,"弹药箱",300,0.5f,2,1,0,"🧰");
    addLoot(-3,0,"急救包",400,0.4f,2,2,1,"🩹");
    addLoot( 3,0,"急救包",400,0.4f,2,2,1,"🩹");
    // 0.9.9: supply shop removed (Minecraft pivot: no shops/money; gear via crafting/creative)
    // corner trees/rocks (visual rounds, no colliders, off the lanes)
    const float tr[6][2]={{-52,-48},{52,-48},{-52,48},{52,48},{-52,0},{52,0}};
    for(auto& q: tr){ Round c; c.pos={q[0],3.4f,q[1]}; c.scale={3.2f,3.6f,3.2f}; c.color[0]=0.2f;c.color[1]=0.45f;c.color[2]=0.2f;c.color[3]=1; c.kind=0; rounds.push_back(c);
        box({q[0],1.2f,q[1]},{0.5f,2.4f,0.5f},0.4f,0.3f,0.2f,false); }
    chunks.keepActiveAt(0,0); chunks.keepActiveAt(spawnA.x,spawnA.z); chunks.keepActiveAt(spawnB.x,spawnB.z);
}
void World::buildHongKong() {
    // ===== 0.9 HONG KONG MAP (1:1 meter layout, stylized homage, all original geometry) =====
    // Coordinates in meters. Victoria Harbour is 1000m wide (z -500..500) between
    // Kowloon Peninsula (north, z<-500) and Hong Kong Island (south, z>500), matching
    // the real TST-Central crossing distance. Detailed district (interiors, doors,
    // shops): Tsim Sha Tsui waterfront + Central/Wan Chai + Mong Kok + Sham Shui Po.
    // The rest of HK Island / Kowloon is simplified massing (solid blocks, coarse
    // colliders, no interiors) to be filled district-by-district in later versions.
    // Landmark-inspired shapes are original stylized interpretations, not copies.
    boxes.clear(); doors.clear(); vehicles.clear(); peds.clear(); loots.clear(); shops.clear(); lamps.clear(); trafficLights.clear();
    gulls.clear(); tosses.clear(); props.clear(); particles.clear(); decals.clear(); rounds.clear();
    // 0.9.3: seagull flocks circling over Victoria Harbour (few, distance-culled in Renderer)
    { const float gc[5][4]={{-60,-120,70,30},{120,80,55,24},{-260,200,80,34},{240,-260,65,28},{0,0,90,38}};
      for(int i=0;i<10;i++){ Gull g; g.center={gc[i%5][0]+(i/5)*30.0f, 0, gc[i%5][1]+(i/5)*-40.0f};
          g.radius=gc[i%5][2]+(i%3)*12.0f; g.height=gc[i%5][3]+(i%4)*2.5f;
          g.phase=i*0.83f; g.speed=0.16f+(i%4)*0.03f; gulls.push_back(g); } }
    auto sign=[&](float x,float y,float z,float w,float h,int id,float rotY=0.0f){
        StaticBox sb; sb.center={x,y,z}; sb.size={w,h,0.12f}; sb.color[0]=1;sb.color[1]=1;sb.color[2]=1;sb.color[3]=1;
        sb.collider=false; sb.tex=12+id; sb.uvScale=1.0f; sb.emissive=1.0f; // 0.9.5: shader multiplies emissive by sign texture (was blown white) sb.rotY=rotY; boxes.push_back(sb);
    };
    // ---- ground / water ----
    box({0,-0.1f,1050}, {3000,0.2f,1100}, 0.16f,0.3f,0.14f, false);   // HK Island land z 500..1600
    box({0,-0.1f,-1050}, {3000,0.2f,1100}, 0.16f,0.3f,0.14f, false);  // Kowloon land z -1600..-500
    box({0,0.02f,0}, {3000,0.05f,1000}, 0.08f,0.32f,0.55f, false);    // Victoria Harbour
    boxes.back().emissive=0.25f; boxes.back().tex=0; boxes.back().mat=4; // 0.9.4 water material
    box({0,0.015f,1650}, {3000,0.03f,100}, 0.08f,0.32f,0.55f, false); // south sea
    boxes.back().emissive=0.25f; boxes.back().tex=0; boxes.back().mat=4;
    box({0,0.03f,1560}, {3000,0.06f,80}, 0.86f,0.76f,0.55f, false);   // south beach sand
    box({0,0.04f,1598}, {3000,0.02f,0.4f}, 0.95f,0.97f,1.0f, false);  // foam line
    boxes.back().emissive=0.2f; boxes.back().tex=0;
    // seawalls (colliders) with gaps at bridge (x -10..10) and ferry piers (x -308..-292)
    for(int side=-1;side<=1;side+=2){
        float z=side*500.0f;
        box({-904,0.6f,z}, {1192,1.2f,1.5f}, 0.55f,0.55f,0.53f); // -1500..-308 (pier gap -308..-292)
        box({755,0.6f,z}, {1490,1.2f,1.5f}, 0.55f,0.55f,0.53f);
        box({-151,0.6f,z}, {282,1.2f,1.5f}, 0.55f,0.55f,0.53f); // between pier gap and bridge gap
    }
    // ---- cross-harbour bridge (drivable, x=0) ----
    box({0,0.05f,0}, {16,0.1f,1000}, 0.12f,0.12f,0.13f, false);       // deck (near-flush)
    box({-8.2f,0.7f,0}, {0.5f,1.4f,1000}, 0.6f,0.62f,0.65f);          // barriers
    box({8.2f,0.7f,0}, {0.5f,1.4f,1000}, 0.6f,0.62f,0.65f);
    for(float z=-400;z<=400;z+=100){ box({-8.2f,3.2f,z}, {0.3f,5.0f,0.3f}, 0.4f,0.4f,0.45f, false); box({8.2f,3.2f,z}, {0.3f,5.0f,0.3f}, 0.4f,0.4f,0.45f, false);
        box({0,5.6f,z}, {17,0.3f,0.3f}, 0.4f,0.4f,0.45f, false); }    // light gantries
    for(float z=-480;z<=480;z+=24) box({0,0.12f,z}, {0.3f,0.02f,3}, 0.9f,0.9f,0.85f, false); // lane dashes
    // ferry piers (walkable decks into the harbour at x=-300)
    for(int side=-1;side<=1;side+=2){
        float zc=side*478.0f;
        box({-300,0.15f,zc}, {14,0.3f,44}, 0.5f,0.42f,0.3f);           // pier deck (0.3m step-up)
        box({-300,2.2f,side*496.0f}, {16,3.4f,10}, 0.85f,0.87f,0.85f); // pier building (solid)
        box({-300,4.1f,side*496.0f}, {17,0.25f,11}, 0.1f,0.45f,0.3f, false); // green roof
        sign(-300,3.0f,side*490.8f, 6,1.5f, 7, side<0?0.0f:3.14159f);  // 地鐵站-style pier sign (generic transit)
    }
    // ---- main roads ----
    box({0,0.01f,545}, {2800,0.04f,12}, 0.12f,0.12f,0.13f, false);    // island north-shore road (tram route)
    box({0,0.01f,-545}, {2800,0.04f,12}, 0.12f,0.12f,0.13f, false);   // Kowloon waterfront road
    box({0,0.01f,0}, {14,0.04f,2800}, 0.12f,0.12f,0.13f, false);      // bridge + Nathan Rd / Central axis (under water hidden)
    box({-400,0.01f,-1050}, {10,0.04f,1100}, 0.13f,0.13f,0.14f, false);
    box({400,0.01f,-1050}, {10,0.04f,1100}, 0.13f,0.13f,0.14f, false);
    box({300,0.01f,1050}, {10,0.04f,1100}, 0.13f,0.13f,0.14f, false);
    box({-300,0.01f,1050}, {10,0.04f,1100}, 0.13f,0.13f,0.14f, false);
    box({0,0.01f,-850}, {2800,0.04f,10}, 0.13f,0.13f,0.14f, false);   // Kowloon E-W (Mong Kok / SSP)
    box({0,0.01f,-1150}, {2800,0.04f,10}, 0.13f,0.13f,0.14f, false);
    box({0,0.01f,850}, {2800,0.04f,10}, 0.13f,0.13f,0.14f, false);    // Island E-W
    box({0,0.01f,1150}, {2800,0.04f,10}, 0.13f,0.13f,0.14f, false);
    // tram tracks (two steel lines on island road)
    box({0,0.05f,542.5f}, {1200,0.02f,0.18f}, 0.7f,0.72f,0.75f, false);
    box({0,0.05f,547.5f}, {1200,0.02f,0.18f}, 0.7f,0.72f,0.75f, false);
    // promenades
    box({0,0.05f,-522}, {700,0.08f,26}, 0.62f,0.62f,0.6f, false);     // TST promenade
    box({0,0.05f,522}, {700,0.08f,26}, 0.62f,0.62f,0.6f, false);      // Central promenade
    // traffic lights at detailed-district junctions
    trafficLights.push_back({8,0,-538}); trafficLights.push_back({-8,0,538});
    trafficLights.push_back({8,0,-842}); trafficLights.push_back({-592,0,-842});
    // lamps along detailed roads
    for(float x=-240;x<=240;x+=80){ lamps.push_back({x,4.5f,-534}); lamps.push_back({x,4.5f,534}); // 0.9.7: lamp spacing doubled (fewer street lights)
        box({x,2.2f,-534}, {0.18f,4.4f,0.18f}, 0.3f,0.3f,0.32f); box({x,4.5f,-534}, {0.5f,0.25f,0.5f}, 1.0f,0.95f,0.7f, false);
        box({x,2.2f,534}, {0.18f,4.4f,0.18f}, 0.3f,0.3f,0.32f); box({x,4.5f,534}, {0.5f,0.25f,0.5f}, 1.0f,0.95f,0.7f, false); }
    // 0.9.5: removed duplicate Nathan Rd lamps at x=+-8 (they overlapped the
    // +-8.5 row added later: double pools/cones flickering over each other).
    // Bridge lamps (x=8, z=-40..40) kept, now with poles.
    for(float z=-40;z<=40;z+=40){ lamps.push_back({8,4.5f,z});
        box({8,2.2f,z}, {0.18f,4.4f,0.18f}, 0.3f,0.3f,0.32f); box({8,4.5f,z}, {0.5f,0.25f,0.5f}, 1.0f,0.95f,0.7f, false); }
    // ===== DETAILED DISTRICT: Tsim Sha Tsui (Kowloon south tip) =====
    // Clock Tower (stylized original: slender shaft + clock faces + pyramid cap)
    box({60,11,-528}, {3.2f,22,3.2f}, 0.78f,0.62f,0.45f);
    box({60,22.6f,-528}, {3.8f,1.2f,3.8f}, 0.7f,0.55f,0.4f, false);
    boxR({60,24.2f,-528}, {3.0f,2.2f,3.0f}, 0.35f,0.3f,0.28f, 0, 0.785f);
    for(int f=0;f<4;f++){ float a=f*1.5708f; float fx=60+std::sin(a)*1.65f, fz=-528+std::cos(a)*1.65f;
        box({fx,20.5f,fz}, {1.8f,1.8f,0.1f}, 0.95f,0.95f,0.9f, false); boxes.back().emissive=0.5f; boxes.back().tex=0; boxes.back().rotY=a;
        box({fx,20.5f,fz}, {0.12f,0.8f,0.14f}, 0.1f,0.1f,0.12f, false); boxes.back().rotY=a; }
    building(-80,-580, 12,10, 6, 0.72f,0.6f,0.48f, true, "藥房");       // pharmacy
    building(40,-600, 13,10, 6.5f, 0.65f,0.62f,0.7f, true, "服裝店");   // clothes
    building(-160,-620, 11,10, 5, 0.75f,0.63f,0.5f, true, "安全屋");   // safehouse
    building(120,-600, 14,11, 7, 0.6f,0.58f,0.66f, true, "警局");      // police
    building(-40,-640, 12,10, 8, 0.7f,0.6f,0.52f, true, "唐樓");       // tong lau
    building(90,-650, 12,10, 9, 0.68f,0.64f,0.55f, true, "唐樓");
    building(-200,-580, 12,10, 7, 0.73f,0.61f,0.49f, true, "唐樓");
    building(190,-620, 13,11, 8, 0.66f,0.6f,0.58f, true, "酒店");
    sign(-80,4.2f,-574.8f, 7,1.6f, 1); sign(40,4.4f,-594.8f, 7,1.6f, 2);
    sign(-40,4.2f,-634.8f, 7,1.6f, 0); sign(90,4.2f,-644.8f, 7,1.6f, 3);
    sign(-200,4.2f,-574.8f, 7,1.6f, 6); sign(190,4.6f,-614.3f, 8,1.8f, 4);
    // MTR entrance (TST): kiosk + sign
    box({0,1.1f,-562}, {5,2.2f,3}, 0.3f,0.32f,0.36f);
    box({0,2.35f,-562}, {5.6f,0.2f,3.6f}, 0.15f,0.15f,0.18f, false);
    sign(0,1.7f,-560.4f, 4.5f,1.1f, 7);
    // footbridge over waterfront road (deck + 0.3m stairs)
    box({80,4.6f,-545}, {4,0.3f,20}, 0.55f,0.57f,0.6f);
    box({78.2f,5.5f,-545}, {0.15f,1.2f,20}, 0.4f,0.42f,0.45f, false);
    box({81.8f,5.5f,-545}, {0.15f,1.2f,20}, 0.4f,0.42f,0.45f, false);
    for(int i=0;i<14;i++){ box({80,0.15f+i*0.32f,-558.5f-i*0.9f}, {4,0.3f,1.0f}, 0.55f,0.57f,0.6f);
                          box({80,0.15f+i*0.32f,-531.5f+i*0.9f}, {4,0.3f,1.0f}, 0.55f,0.57f,0.6f); }
    // market stalls （排檔） along TST side street
    for(int i=0;i<6;i++){ float sx=-120+i*16.0f;
        box({sx,0.55f,-556}, {3.2f,1.1f,2.2f}, 0.5f,0.38f,0.24f);
        boxR({sx,2.5f,-556}, {3.8f,0.08f,3.0f}, 0.75f,0.25f+0.08f*i,0.2f, 0.22f, 0);
        box({sx-1.5f,1.25f,-557.2f}, {0.1f,2.5f,0.1f}, 0.35f,0.35f,0.38f, false);
        box({sx+1.5f,1.25f,-557.2f}, {0.1f,2.5f,0.1f}, 0.35f,0.35f,0.38f, false); }
    // ===== DETAILED DISTRICT: Central + Wan Chai (HK Island north shore) =====
    // IFC-inspired tapered tower (stylized, ~120m gameplay height, stacked shrinking tiers)
    box({-120,20,580}, {26,40,26}, 0.55f,0.62f,0.7f); boxes.back().mat=1; // 0.9.4 glass curtain
    box({-120,55,580}, {21,30,21}, 0.58f,0.65f,0.72f); boxes.back().mat=1;
    box({-120,82,580}, {16,24,16}, 0.6f,0.67f,0.74f); boxes.back().mat=1;
    box({-120,102,580}, {11,16,11}, 0.62f,0.69f,0.76f); boxes.back().mat=1;
    box({-120,114,580}, {6,8,6}, 0.65f,0.72f,0.78f); boxes.back().mat=1;
    boxes.back().emissiveNight=0.4f;
    // Bank-of-China-inspired triangular-braced tower (stylized: shaft + diagonal braces + pointed top)
    box({80,45,590}, {18,90,18}, 0.6f,0.66f,0.72f); boxes.back().mat=1; // glass curtain
    for(int i=0;i<4;i++){ float y=12+i*22.0f;
        boxR({80,y,599.2f}, {20,2.2f,0.4f}, 0.3f,0.34f,0.4f, 0, 0); boxes.back().rotX=0.6f;
        boxR({80,y,580.8f}, {20,2.2f,0.4f}, 0.3f,0.34f,0.4f, 0, 0); boxes.back().rotX=-0.6f; }
    boxR({80,95,590}, {12,10,12}, 0.6f,0.66f,0.72f, 0, 0.785f);
    box({80,103,590}, {0.4f,8,0.4f}, 0.3f,0.3f,0.33f, false);
    boxes.back().emissive=0.8f; boxes.back().tex=0;
    building(0,620, 12,10, 6, 0.74f,0.62f,0.5f, true, "便利店");       // convenience store
    building(-60,640, 12,10, 8, 0.68f,0.6f,0.54f, true, "唐樓");
    building(150,620, 13,11, 9, 0.64f,0.6f,0.62f, true, "寫字樓");
    building(-190,610, 12,10, 7, 0.71f,0.61f,0.5f, true, "唐樓");
    building(420,580, 12,10, 6, 0.76f,0.64f,0.52f, true, "診所");      // Wan Chai clinic
    building(470,610, 12,10, 8, 0.67f,0.59f,0.53f, true, "唐樓");
    building(380,620, 11,10, 7, 0.7f,0.63f,0.51f, true, "唐樓");
    sign(0,4.2f,625.2f, 7,1.6f, 4); sign(-60,4.2f,645.2f, 7,1.6f, 0);
    sign(420,4.2f,585.2f, 7,1.6f, 1); sign(470,4.2f,615.2f, 7,1.6f, 6);
    sign(150,4.6f,625.7f, 8,1.8f, 3); sign(-190,4.2f,615.2f, 7,1.6f, 5);
    // MTR entrance (Central)
    box({-30,1.1f,562}, {5,2.2f,3}, 0.3f,0.32f,0.36f);
    box({-30,2.35f,562}, {5.6f,0.2f,3.6f}, 0.15f,0.15f,0.18f, false);
    sign(-30,1.7f,563.6f, 4.5f,1.1f, 7);
    // Peak Tram inclined track visual (from Central toward the Peak, decorative)
    // 0.9.4 fix (device report "天上这些建模"): the track slabs floated in mid-air
    // up to y=39 with nothing under them. Support pillars now run from the
    // ground to every segment (visual only, no collider change).
    for(int i=0;i<10;i++){ float t=i/9.0f; float tx=-60+t*180.0f, tz=660+t*300.0f, ty=1.0f+t*38.0f;
        box({tx,ty,tz}, {2.2f,0.25f,36}, 0.35f,0.3f,0.28f, false); boxes.back().rotX=0.12f; boxes.back().rotY=0.54f;
        if (ty > 1.2f) box({tx,ty/2,tz}, {0.7f,ty,0.7f}, 0.42f,0.4f,0.38f, false); // support pillar
    }
    box({30,20,810}, {2.6f,2.6f,6}, 0.75f,0.2f,0.15f, false); // tram car on the incline (decorative)
    // ===== DETAILED: Mong Kok (dense tong lau + gun shop + market) =====
    building(0,-860, 12,10, 7, 0.7f,0.6f,0.5f, true, "槍店");          // gun shop
    building(-40,-880, 11,10, 10, 0.68f,0.59f,0.51f, true, "唐樓");
    building(45,-885, 11,10, 11, 0.66f,0.6f,0.54f, true, "唐樓");
    building(-15,-820, 10,9, 9, 0.72f,0.62f,0.5f, true, "唐樓");
    building(70,-840, 11,10, 8, 0.69f,0.61f,0.52f, true, "唐樓");
    building(-75,-845, 11,10, 9, 0.67f,0.58f,0.5f, true, "唐樓");
    sign(0,4.4f,-854.8f, 7,1.6f, 3); sign(-40,4.2f,-874.8f, 7,1.6f, 0);
    sign(45,4.2f,-879.8f, 7,1.6f, 2); sign(-15,4.2f,-815.3f, 7,1.6f, 1);
    sign(70,4.2f,-834.8f, 7,1.6f, 4); sign(-75,4.2f,-839.8f, 7,1.6f, 6);
    // overhead neon signs across Mong Kok street (vertical boards)
    for(int i=0;i<5;i++){ float sx=-50+i*25.0f; sign(sx,7.5f,-852, 8,1.7f, i%7); }
    // market stalls Mong Kok
    for(int i=0;i<8;i++){ float sx=-70+i*18.0f;
        box({sx,0.55f,-868}, {3.4f,1.1f,2.4f}, 0.5f,0.38f,0.24f);
        boxR({sx,2.6f,-868}, {4.0f,0.08f,3.2f}, 0.2f,0.55f,0.6f, 0.2f, 0);
        box({sx,1.35f,-866.8f}, {2.6f,0.5f,0.5f}, 0.85f,0.6f,0.3f, false); }
    // ===== DETAILED: Sham Shui Po (garage + car dealer + old factory) =====
    building(-600,-860, 14,11, 6, 0.62f,0.58f,0.55f, true, "車庫");    // garage
    building(-560,-860, 12,10, 5.5f, 0.66f,0.6f,0.52f, true, "車行");  // car dealer
    building(-650,-900, 22,14, 9, 0.6f,0.52f,0.45f, true, "工廠");     // old factory
    building(-520,-900, 11,10, 8, 0.69f,0.6f,0.51f, true, "唐樓");
    building(-690,-850, 11,10, 7, 0.68f,0.59f,0.5f, true, "唐樓");
    sign(-600,4.2f,-854.3f, 8,1.8f, 5); sign(-560,4.2f,-854.8f, 7,1.6f, 3);
    sign(-650,5.0f,-892.8f, 9,1.8f, 5); sign(-520,4.2f,-894.8f, 7,1.6f, 0);
    // factory chimney
    box({-660,14,-905}, {2.5f,18,2.5f}, 0.55f,0.4f,0.34f);
    box({-660,23.4f,-905}, {3.0f,1.0f,3.0f}, 0.4f,0.35f,0.3f, false);
    // ===== Hills: Victoria Peak (island center-south) + Lion Rock (Kowloon north) =====
    // Stepped terraces (stylized heights for gameplay; real Peak 552m / Lion Rock 495m).
    auto hill=[&](float cx,float cz,float base,float top,float r0,float g0,float b0){
        int steps=8;
        for(int i=0;i<steps;i++){ float t=i/(float)steps; float sz=base*(1.0f-t*0.78f); float y=(i+1)*(top/steps);
            box({cx,y/2,cz}, {sz,y,sz*0.8f}, r0*(1-t*0.2f),g0*(1-t*0.15f),b0, i==0); }
    };
    hill(150,1000, 420, 56, 0.2f,0.42f,0.2f);   // Victoria Peak massif
    hill(500,-1350, 380, 48, 0.22f,0.4f,0.2f);  // Lion Rock massif
    hill(-700,1200, 360, 40, 0.2f,0.4f,0.2f);   // island west hills
    hill(-900,-1250, 340, 36, 0.22f,0.4f,0.2f); // Kowloon west hills
    // Peak viewpoint platform + railing + stairs (0.3m steps up the south face)
    box({150,57,1000}, {26,1.0f,20}, 0.6f,0.6f,0.58f);
    box({150,58.2f,990.5f}, {26,1.4f,0.2f}, 0.35f,0.35f,0.38f, false);
    box({150,58.2f,1009.5f}, {26,1.4f,0.2f}, 0.35f,0.35f,0.38f, false);
    for(int i=0;i<60;i++) box({150,0.15f+i*0.95f,1150.0f-i*2.5f}, {5,0.3f,2.6f}, 0.55f,0.53f,0.5f);
    // ===== Tiny New Territories farm corner (NW) =====
    box({-1200,0.03f,-1350}, {220,0.06f,160}, 0.45f,0.34f,0.22f, false); // dirt ground (TEX_DIRT)
    for(int i=0;i<8;i++) box({-1260+i*16.0f,0.25f,-1380}, {10,0.5f,70}, 0.3f,0.5f,0.22f, false); // crop rows
    building(-1150,-1320, 12,10, 5, 0.75f,0.63f,0.5f, true, "農舍");   // farmhouse
    // barn: red walls + gambrel-ish roof (two sloped slabs), open front
    box({-1230,2.2f,-1310}, {14,4.4f,10}, 0.62f,0.2f,0.14f);
    boxR({-1230,5.4f,-1312.5f}, {15,0.18f,6.5f}, 0.4f,0.18f,0.12f, 0.5f, 0);
    boxR({-1230,5.4f,-1307.5f}, {15,0.18f,6.5f}, 0.44f,0.2f,0.13f, -0.5f, 0);
    // silo: stacked octagon-ish boxes
    for(int i=0;i<5;i++) box({-1195,1.5f+i*3.0f,-1305}, {4.4f,3.0f,4.4f}, 0.68f,0.7f,0.72f);
    boxR({-1195,16.2f,-1305}, {3.6f,1.6f,3.6f}, 0.5f,0.52f,0.55f, 0, 0.785f);
    for(int i=0;i<6;i++) box({-1250+i*13.0f,0.7f,-1345}, {1.6f,1.4f,1.6f}, 0.8f,0.68f,0.35f); // hay bales
    // tractor (simple, decorative collider)
    box({-1170,0.8f,-1335}, {2.0f,1.2f,3.6f}, 0.2f,0.5f,0.25f);
    box({-1170,1.9f,-1336}, {1.8f,1.1f,1.6f}, 0.18f,0.42f,0.22f, false);
    box({-1171.1f,0.55f,-1333.6f}, {0.3f,1.1f,1.1f}, 0.1f,0.1f,0.12f, false);
    box({-1168.9f,0.55f,-1333.6f}, {0.3f,1.1f,1.1f}, 0.1f,0.1f,0.12f, false);
    // fences around farm
    for(float x=-1280;x<=-1120;x+=8) box({x,0.5f,-1295}, {0.15f,1.0f,0.15f}, 0.45f,0.33f,0.2f, false);
    box({-1200,0.85f,-1295}, {170,0.12f,0.1f}, 0.45f,0.33f,0.2f, false);
    // ===== Massing: simplified city blocks (solid, coarse colliders, no interiors) =====
    // Deterministic pseudo-random grid; skips detailed districts, hills, roads, harbour.
    unsigned rng=20261121u; auto rnd=[&](){ rng=rng*1664525u+1013904223u; return (rng>>8)/16777216.0f; };
    auto nearDetailed=[&](float x,float z){
        if(z>-720&&z<-480&&x>-280&&x<280) return true;        // TST
        if(z>480&&z<720&&x>-280&&x<280) return true;          // Central
        if(z>480&&z<680&&x>330&&x<560) return true;           // Wan Chai
        if(z>-950&&z<-780&&x>-140&&x<140) return true;        // Mong Kok
        if(z>-950&&z<-780&&x>-740&&x<-460) return true;       // Sham Shui Po
        if(z<-1250&&x<-1050) return true;                     // farm corner
        if(std::abs(x-150)<260&&std::abs(z-1000)<240) return true;  // Peak
        if(std::abs(x-500)<240&&std::abs(z+1350)<220) return true;  // Lion Rock
        if(std::abs(x+700)<220&&std::abs(z-1200)<200) return true;
        if(std::abs(x+900)<200&&std::abs(z+1250)<180) return true;
        return false;
    };
    for(float gx=-1400;gx<=1400;gx+=55) for(float gz=-1500;gz<=1500;gz+=55){
        if(gz>-520&&gz<520) continue;                          // harbour
        if(gz>1480) continue;                                  // beach
        float x=gx+(rnd()-0.5f)*22, z=gz+(rnd()-0.5f)*22;
        if(nearDetailed(x,z)) continue;
        if(std::abs(z-545)<16||std::abs(z+545)<16||std::abs(z-850)<14||std::abs(z+850)<14||std::abs(z-1150)<14||std::abs(z+1150)<14) continue;
        if(std::abs(x)<16||std::abs(x-300)<14||std::abs(x+300)<14||std::abs(x-400)<14||std::abs(x+400)<14) continue;
        if(rnd()<0.22f) continue;                              // gaps / parks
        float w=18+rnd()*22, d=18+rnd()*22;
        float h=14+rnd()*rnd()*85;                             // 14..~99m towers
        float cr=0.55f+rnd()*0.3f, cg=0.52f+rnd()*0.28f, cb=0.5f+rnd()*0.3f;
        box({x,h/2,z}, {w,h,d}, cr,cg,cb);
        boxes.back().emissiveNight=0.35f;       // lit windows feel at night
        if(rnd()<0.3f) box({x,h+1.2f,z}, {w*0.5f,2.4f,d*0.5f}, cr*0.9f,cg*0.9f,cb*0.9f, false); // rooftop block
    }
    // Causeway Bay / North Point denser shore massing (east island)
    for(float gx=600;gx<=1250;gx+=48){ float h=25+rnd()*55; box({gx+(rnd()-0.5f)*14,h/2,600+(rnd()-0.5f)*30}, {20+rnd()*14,h,20+rnd()*14}, 0.6f+rnd()*0.25f,0.58f+rnd()*0.22f,0.55f+rnd()*0.25f); boxes.back().emissiveNight=0.35f; }
    // ===== 0.9.3 vegetation: palms / banyans / pines / bushes / grass / planters =====
    // Trunks collide; canopies, bushes and tufts do not. Counts kept modest for
    // the Kirin 985 (static batch; see README perf notes).
    auto palm=[&](float x,float z,float h){
        box({x,h/2,z}, {0.28f,h,0.28f}, 0.45f,0.36f,0.26f); // trunk (collider)
        for(int i=0;i<6;i++){ float a=i*1.047f;
            boxR({x+std::sin(a)*1.1f,h+0.15f,z+std::cos(a)*1.1f}, {0.5f,0.06f,2.4f}, 0.16f,0.42f,0.2f, 0.35f, a); }
        { Round cr; cr.kind=0; cr.pos={x,h+0.1f,z}; cr.scale={0.75f,0.5f,0.75f};
          cr.color[0]=0.4f; cr.color[1]=0.3f; cr.color[2]=0.18f; rounds.push_back(cr); } // 0.9.5 round crown
    };
    auto banyan=[&](float x,float z,float s){
        box({x,1.4f*s,z}, {0.5f*s,2.8f*s,0.5f*s}, 0.4f,0.3f,0.2f); // trunk (collider)
        // 0.9.5: round sphere canopies (were boxes)
        auto canopy=[&](float cx,float cy,float cz,float sc,float r,float g,float b){
            Round rd; rd.kind=0; rd.pos={cx,cy,cz}; rd.scale={sc,sc*0.55f,sc};
            rd.color[0]=r; rd.color[1]=g; rd.color[2]=b; rounds.push_back(rd); };
        canopy(x,3.4f*s,z,3.8f*s,0.15f,0.4f,0.18f);
        canopy(x+1.2f*s,2.9f*s,z+0.8f*s,2.4f*s,0.18f,0.45f,0.2f);
        canopy(x-1.1f*s,3.0f*s,z-0.9f*s,2.2f*s,0.13f,0.38f,0.16f);
    };
    auto pine=[&](float x,float z,float h){
        box({x,0.9f,z}, {0.3f,1.8f,0.3f}, 0.38f,0.28f,0.18f); // trunk (collider)
        boxR({x,1.8f+h*0.35f,z}, {1.9f,h*0.7f,1.9f}, 0.1f,0.32f,0.16f, 0, 0.785f);
        boxR({x,1.8f+h*0.75f,z}, {1.2f,h*0.55f,1.2f}, 0.12f,0.36f,0.18f, 0, 0.785f);
    };
    auto bush=[&](float x,float z,float s){
        // 0.9.5: round bushes (squashed spheres)
        { Round b1; b1.kind=0; b1.pos={x,0.4f*s,z}; b1.scale={1.15f*s,0.75f*s,1.15f*s};
          b1.color[0]=0.16f; b1.color[1]=0.4f; b1.color[2]=0.2f; rounds.push_back(b1);
          Round b2; b2.kind=0; b2.pos={x+0.4f*s,0.55f*s,z+0.3f*s}; b2.scale={0.75f*s,0.55f*s,0.75f*s};
          b2.color[0]=0.2f; b2.color[1]=0.46f; b2.color[2]=0.22f; rounds.push_back(b2); }
    };
    // palm rows on both promenades (keep the bridge corridor |x|<10 clear)
    for(float x=-320;x<=320;x+=32){ if(std::abs(x)<10) continue; palm(x+(rnd()-0.5f)*6,-516,4.5f+rnd()*1.5f); palm(x+(rnd()-0.5f)*6,516,4.5f+rnd()*1.5f); }
    // banyans in detailed districts (sidewalk spots, clear of doors/roads)
    const float banSpots[10][2]={{-30,-560},{70,-560},{-120,-600},{150,-600},{30,560},{-90,560},{180,600},{400,600},{-30,-840},{60,-840}};
    for(auto& bs:banSpots) banyan(bs[0],bs[1],0.9f+rnd()*0.4f);
    // pines on the Peak slopes + Lion Rock foot
    for(int i=0;i<14;i++) pine(60+rnd()*260, 900+rnd()*220, 3.5f+rnd()*2.5f);
    for(int i=0;i<10;i++) pine(380+rnd()*240, -1420+rnd()*180, 3.5f+rnd()*2.5f);
    // bushes + grass tufts + planters along promenades and district streets
    for(int i=0;i<40;i++){ float x=-340+rnd()*680; bush(x, (i%2? -528:528)+(rnd()-0.5f)*4, 0.8f+rnd()*0.5f); }
    for(int i=0;i<24;i++){ float x=-200+rnd()*400; bush(x, -570-rnd()*90, 0.7f+rnd()*0.5f); }
    for(int i=0;i<120;i++){ float x=-500+rnd()*1000, z=(rnd()<0.5f? -520-rnd()*140 : 520+rnd()*140);
        box({x,0.22f,z}, {0.5f,0.45f,0.5f}, 0.2f,0.48f,0.22f, false); } // grass tufts (no collider)
    // 0.9.7 wilderness-survival style natural detail (style concepts only, from
    // open-source survival/open-world games: rounded rocks, soft vegetation,
    // painterly outdoor forms; all original procedural boxes -> rounded in the
    // 0.9.7 batch bake). Visual only (no colliders), kept off roads/doors.
    for(int i=0;i<26;i++){ float x=40+rnd()*420, z=880+rnd()*300; float s=0.6f+rnd()*1.6f; // Peak slopes
        box({x,s*0.28f,z}, {s,s*0.55f,s*0.8f}, 0.52f,0.52f,0.5f, false); }
    for(int i=0;i<20;i++){ float x=360+rnd()*320, z=-1460+rnd()*220; float s=0.6f+rnd()*1.5f; // Lion Rock foot
        box({x,s*0.28f,z}, {s,s*0.55f,s*0.8f}, 0.5f,0.5f,0.48f, false); }
    for(int i=0;i<18;i++){ float x=-520+rnd()*1040, z=(i%2? -560-rnd()*30 : 560+rnd()*30); float s=0.4f+rnd()*0.7f; // harbour-edge rocks
        box({x,s*0.25f,z}, {s,s*0.5f,s*0.75f}, 0.55f,0.54f,0.5f, false); }
    for(int i=0;i<24;i++){ float x=60+rnd()*380, z=900+rnd()*260; bush(x,z,0.9f+rnd()*0.7f); } // Peak shrubs
    for(float x=-300;x<=300;x+=50){ // promenade planters with shrubs (bridge corridor clear)
        if(std::abs(x)<10) continue;
        box({x,0.3f,-530}, {2.2f,0.6f,1.0f}, 0.55f,0.5f,0.45f); bush(x,-530,1.1f);
        box({x,0.3f,530}, {2.2f,0.6f,1.0f}, 0.55f,0.5f,0.45f); bush(x,530,1.1f); }
    // ===== shops (zones in front of doors) =====
    auto shop=[&](float x,float z,const char* t,const char* n){ ShopZone s; s.x=x; s.z=z; s.type=t; s.name=n; shops.push_back(s); };
    shop(0,-852,"gun","槍店·旺角"); shop(0,628,"store","便利店·中環"); shop(420,588,"clinic","診所·灣仔");
    shop(-560,-852,"car","車行·深水埗"); shop(40,-592,"clothes","服裝店·尖沙咀"); shop(-80,-572,"pharm","藥房·尖沙咀");
    shop(-160,-612,"safe","安全屋·尖沙咀"); shop(-600,-852,"garage","車庫·深水埗");
    // 0.9.6 CGTE chunk tiers: spawn + every shop chunk is PERMANENT （永久刷新）
    chunks.keepActiveAt(20, -525);
    for (auto& s : shops) chunks.keepActiveAt(s.x, s.z);
    // ===== vehicles =====
    auto addCar=[&](float x,float z,float yaw,const char* type,const char* name,float r,float g,float b,float ms,bool pol=false,bool traf=false){
        Vehicle v; v.pos={x,0,z}; v.yaw=yaw; v.type=type; v.name=name; v.color[0]=r;v.color[1]=g;v.color[2]=b;v.color[3]=1; v.maxSpeed=ms; v.police=pol; v.traffic=traf; vehicles.push_back(v);
    };
    addCar(14,-535,1.57f,"sedan","轿车",0.8f,0.2f,0.15f,46);
    addCar(-24,-535,1.57f,"taxi","的士",0.78f,0.07f,0.07f,46);
    addCar(30,535,-1.57f,"suv","SUV",0.3f,0.3f,0.35f,42);
    addCar(-18,535,-1.57f,"pickup","皮卡",0.25f,0.45f,0.7f,40);
    addCar(10,-870,0,"moto","摩托车",0.85f,0.35f,0.1f,52);
    addCar(-580,-845,1.57f,"sedan","轿车",0.2f,0.6f,0.3f,46);
    addCar(430,565,1.57f,"taxi","的士",0.78f,0.07f,0.07f,46);
    addCar(112,-588,0.5f,"police","警车",0.9f,0.9f,0.95f,48,true);
    addCar(-60,-528,1.57f,"bus","双层巴士",0.85f,0.65f,0.15f,28);      // parked double-decker (TST)
    addCar(90,528,-1.57f,"bus","双层巴士",0.75f,0.2f,0.15f,28);       // parked double-decker (Central)
    addCar(-200,545,1.57f,"tram","叮叮车",0.15f,0.5f,0.3f,14,false,true); // tram traffic (island shore)
    addCar(260,545,-1.57f,"tram","叮叮车",0.7f,0.3f,0.55f,14,false,true);
    addCar(-300,-300,0,"ferry","渡轮",0.94f,0.94f,0.92f,8,false,true);    // harbour ferry (decorative route)
    addCar(3,-200,0,"sedan","轿车",0.6f,0.6f,0.65f,46,false,true);    // bridge traffic
    addCar(-3,240,3.14f,"sedan","轿车",0.25f,0.45f,0.7f,46,false,true);
    addCar(3,-700,0,"taxi","的士",0.78f,0.07f,0.07f,46,false,true);   // 0.9.4 red HK taxi traffic (Nathan Rd)
    addCar(-3,-1000,3.14159f,"taxi","的士",0.78f,0.07f,0.07f,46,false,true);
    addCar(-400,548.5f,1.5708f,"bus","双层巴士",0.75f,0.2f,0.15f,28,false,true); // island shore bus traffic
    policeCar.pos={112,0,-588}; policeCar.yaw=0.5f; policeCar.police=true; policeCar.type="police"; policeCar.name="警车";
    policeCar.color[0]=0.9f;policeCar.color[1]=0.9f;policeCar.color[2]=0.95f;policeCar.color[3]=1; policeCar.maxSpeed=48;
    // ===== pedestrians (detailed districts only) =====
    const float pedSpots[11][2]={{-60,-540},{30,-545},{100,-560},{-150,-560},{20,540},{-90,545},{140,555},{430,560},{-20,-855},{50,-850},{-580,-855}};
    for(int i=0;i<11;i++){
        Ped p; p.pos={pedSpots[i][0],0,pedSpots[i][1]}; p.tx=p.pos.x; p.tz=p.pos.z;
        p.hostile = i>=8; p.hp = p.hostile?100:60;
        p.color[0]=0.4f+0.05f*i; p.color[1]=0.5f; p.color[2]=0.6f-0.03f*i;
        peds.push_back(p);
    }
    // ===== loot =====
    addLoot(-80,-580,"醫療包",1200,1,1,1,1,"🩹");
    addLoot(40,-600,"名表",9000,0.4f,1,1,3,"⌚");
    addLoot(-160,-620,"現金",2500,0.5f,1,1,1,"💵");
    addLoot(120,-600,"彈藥盒",900,1,1,1,1,"🔫");
    addLoot(0,620,"飲料",100,0.5f,1,1,0,"🥤");
    addLoot(420,580,"醫療包",1200,1,1,1,1,"🩹");
    addLoot(0,-860,"軍用物資",6000,3,2,2,2,"📦");
    addLoot(-40,-880,"金條",12000,1,1,1,4,"🥇");
    addLoot(-600,-860,"工具箱",1500,2,2,1,1,"🧰");
    addLoot(-650,-900,"加密U盤",15000,0.3f,1,1,4,"💾");
    addLoot(-1150,-1320,"罐頭",150,0.5f,1,1,0,"🥫");
    addLoot(-1230,-1310,"廢鐵",300,2,1,1,0,"🔩");
    addLoot(150,1000,"古董花瓶",11000,2,1,2,3,"🏺");   // Peak viewpoint (high value; y ignored, placed at ground level marker)
    loots.back().pos.y=58.0f;
    addLoot(60,-528,"現金",1800,0.5f,1,1,0,"💵");
    addLoot(-120,580,"顯卡",8000,1,1,1,3,"🎮");
    addLoot(80,590,"加密U盤",15000,0.3f,1,1,4,"💾");
    // ===== 0.9.4 street-density pass (real HK street feel, all procedural) =====
    // Reference: public street-scene knowledge of Nathan Road / Mong Kok /
    // Central — continuous shopfront rows, perpendicular neon signboards,
    // zebra crossings, bus stops. Streets feel enclosed, no open grass in
    // city districts. Rows keep clear of existing shop doors/zones and the
    // bridge corridor (|x|<10 at the waterfront roads).
    {
        const char* rowNames[6] = {"唐樓","茶餐廳","唐樓","電器行","唐樓","金舖"};
        // Nathan Road axis (x=0): tong-lau rows both sides, TST -> Mong Kok
        int ri=0;
        for (float z=-575; z>=-745; z-=17, ri++) {
            float h1=9+((ri*37)%7), h2=9+((ri*53)%8);
            building(-16, z, 11, 12, h1, 0.7f,0.6f,0.5f, false, rowNames[ri%6]);
            building( 16, z-8, 11, 12, h2, 0.66f,0.6f,0.55f, false, rowNames[(ri+3)%6]);
            // classic HK perpendicular signboards over the pavement
            sign(-9.2f, 5.2f, z, 1.1f, 3.4f, ri%16, 1.5708f);
            sign( 9.2f, 5.6f, z-8, 1.1f, 3.4f, (ri+2)%16, 1.5708f);
            sign(-10.1f, 3.4f, z, 6.5f, 1.4f, (ri+1)%16, 1.5708f); // 0.9.5: 0.19m gap from wall face (was z-fighting) // shopfront band
            sign( 10.1f, 3.4f, z-8, 6.5f, 1.4f, (ri+4)%16, 1.5708f);
        }
        // Mong Kok E-W street (z=-850): rows north+south of the road
        for (float x=-135; x<=135; x+=18) {
            if (std::abs(x)<14) continue; // keep gun-shop frontage clear
            building(x, -872, 12, 11, 10+((int)(x*7)%6+6)%6, 0.68f,0.59f,0.5f, false, "唐樓");
            building(x+8, -828, 12, 11, 10+((int)(x*11)%6+6)%6, 0.7f,0.62f,0.52f, false, "唐樓");
            sign(x, 5.4f, -865.5f, 1.1f, 3.2f, ((int)x/18+16)%16, 0.0f);
            sign(x+8, 5.4f, -834.5f, 1.1f, 3.2f, ((int)x/18+19)%16, 3.14159f);
        }
        // Central north-shore row (z=545 road, buildings at z~578)
        for (float x=-170; x<=170; x+=19) {
            if (std::abs(x)<12) continue; // keep convenience-store frontage clear
            building(x, 578, 12, 11, 11+((int)(x*5)%7+7)%7, 0.66f,0.62f,0.6f, false, "寫字樓");
            sign(x, 5.0f, 571.5f, 1.1f, 3.2f, ((int)x/19+16)%16, 3.14159f);
        }
        // zebra crossings (flat white stripes, no collider)
        auto zebra=[&](float cx,float cz,bool alongX){
            for (int i=-2;i<=2;i++){
                if (alongX) box({cx+i*2.4f,0.06f,cz},{1.4f,0.02f,5.5f},0.92f,0.92f,0.9f,false);
                else box({cx,0.06f,cz+i*2.4f},{5.5f,0.02f,1.4f},0.92f,0.92f,0.9f,false);
            }
        };
        zebra(0,-545,true); zebra(0,545,true); zebra(0,-850,true); zebra(0,-700,false);
        // bus stops: posts + roof + bench + sign pole (posts collide, rest visual)
        auto busStop=[&](float x,float z,float rotY){
            box({x-1.8f,1.3f,z},{0.15f,2.6f,0.15f},0.35f,0.37f,0.4f);
            box({x+1.8f,1.3f,z},{0.15f,2.6f,0.15f},0.35f,0.37f,0.4f);
            box({x,2.7f,z},{4.4f,0.12f,1.8f},0.2f,0.45f,0.3f,false);
            box({x,0.55f,z},{3.6f,0.1f,0.5f},0.5f,0.38f,0.24f,false);
            box({x+2.6f,1.5f,z},{0.1f,3.0f,0.1f},0.35f,0.37f,0.4f,false);
            sign(x+2.6f,2.9f,z,1.2f,0.7f,7,rotY);
        };
        busStop(-11,-560,1.5708f); busStop(11,-620,1.5708f); busStop(-11,560,1.5708f); busStop(11,-838,0.0f);
        // parked cars along Nathan Road + Central shore (clear of lanes/doors)
        addCar(5.2f,-585,0,"sedan","轿车",0.3f,0.5f,0.8f,46);
        addCar(-5.2f,-635,3.14159f,"taxi","的士",0.78f,0.07f,0.07f,46);
        addCar(5.2f,-685,0,"suv","SUV",0.55f,0.55f,0.6f,42);
        addCar(-60,540.5f,1.5708f,"sedan","轿车",0.7f,0.25f,0.2f,46);
        addCar(120,540.5f,1.5708f,"pickup","皮卡",0.25f,0.45f,0.7f,40);
        addCar(-45,-845.5f,1.5708f,"taxi","的士",0.78f,0.07f,0.07f,46);
        // extra lamps on Nathan Road so the spawn street reads lit at night
        for (float z=-570; z>=-740; z-=84) { // 0.9.7: Nathan Rd lamps halved (fewer street lights)
            lamps.push_back({-8.5f,4.5f,z}); lamps.push_back({8.5f,4.5f,z-21});
            box({-8.5f,2.2f,z},{0.18f,4.4f,0.18f},0.3f,0.3f,0.32f); box({-8.5f,4.5f,z},{0.5f,0.25f,0.5f},1.0f,0.95f,0.7f,false);
            box({8.5f,2.2f,z-21},{0.18f,4.4f,0.18f},0.3f,0.3f,0.32f); box({8.5f,4.5f,z-21},{0.5f,0.25f,0.5f},1.0f,0.95f,0.7f,false);
        }
    }
    // 0.9.5 sidewalks + centre dashes + bollards/hydrants (detail pass:
    // grass strips beside city streets become pavement; visual rounds only)
    {
        auto sidewalk=[&](float cx,float cz,float w,float d){ box({cx,0.05f,cz},{w,0.1f,d},0.62f,0.62f,0.6f,false); };
        sidewalk(-8.6f,-650,3.0f,230); sidewalk(8.6f,-650,3.0f,230);          // Nathan Road
        box({0,0.01f,-850}, {420,0.04f,14}, 0.12f,0.12f,0.13f, false);        // Mong Kok E-W road (was grass)
        sidewalk(0,-858.6f,420,3.0f); sidewalk(0,-841.4f,420,3.0f);           // Mong Kok sidewalks
        sidewalk(0,553.5f,420,3.0f); sidewalk(0,-553.5f,420,3.0f);            // harbour shore roads
        auto dash=[&](float cx,float cz,bool alongZ){
            if(alongZ) box({cx,0.06f,cz},{0.18f,0.02f,2.2f},0.9f,0.85f,0.6f,false);
            else box({cx,0.06f,cz},{2.2f,0.02f,0.18f},0.9f,0.85f,0.6f,false); };
        for(float z=-548; z>=-752; z-=6) dash(0,z,true);                      // Nathan centre line
        for(float x=-200; x<=200; x+=6){ dash(x,-850,false); dash(x,545,false); dash(x,-545,false); }
        auto bollard=[&](float x,float z){
            Round bo; bo.kind=1; bo.pos={x,0.38f,z}; bo.scale={0.24f,0.76f,0.24f};
            bo.color[0]=0.3f; bo.color[1]=0.3f; bo.color[2]=0.33f; rounds.push_back(bo);
            Round cap; cap.kind=0; cap.pos={x,0.78f,z}; cap.scale={0.26f,0.18f,0.26f};
            cap.color[0]=0.85f; cap.color[1]=0.8f; cap.color[2]=0.3f; rounds.push_back(cap); };
        for(float z=-560; z>=-740; z-=12){ bollard(-7.4f,z); bollard(7.4f,z-6); }
        for(float x=-180; x<=180; x+=24){ bollard(x,-842.5f); bollard(x+12,-857.5f); }
        auto hydrant=[&](float x,float z){
            Round hy; hy.kind=1; hy.pos={x,0.35f,z}; hy.scale={0.32f,0.7f,0.32f};
            hy.color[0]=0.8f; hy.color[1]=0.15f; hy.color[2]=0.12f; rounds.push_back(hy);
            Round tp; tp.kind=0; tp.pos={x,0.74f,z}; tp.scale={0.34f,0.26f,0.34f};
            tp.color[0]=0.85f; tp.color[1]=0.7f; tp.color[2]=0.2f; rounds.push_back(tp); };
        hydrant(-9.5f,-600); hydrant(9.5f,-690); hydrant(-40,-843); hydrant(80,-857); hydrant(-60,552); hydrant(60,-552);
    }
    // 0.9.4 sidewalk vending machines (glowing front) + road barriers
    {
        auto vending=[&](float x,float z,float rotY){
            box({x,0.95f,z},{1.1f,1.9f,0.75f},0.75f,0.15f,0.15f); boxes.back().rotY=rotY;
            box({x,1.05f,z},{0.85f,1.3f,0.88f},0.75f,0.9f,1.0f,false); // 0.9.5: proud of body faces (was 0.015m -> flicker) boxes.back().rotY=rotY; boxes.back().emissive=0.85f; boxes.back().tex=0;
        };
        vending(-9,-588,1.5708f); vending(9,-660,1.5708f); vending(-9,-716,1.5708f);
        vending(-60,-556,0); vending(120,-556,0); vending(-30,556,3.14159f); vending(60,-838,3.14159f); vending(-80,-838,3.14159f);
        auto barrier=[&](float x,float z,float rotY){
            box({x,0.5f,z},{2.2f,0.5f,0.35f},0.9f,0.45f,0.1f); boxes.back().rotY=rotY;
            box({x,0.85f,z},{2.2f,0.18f,0.37f},0.95f,0.95f,0.92f,false); boxes.back().rotY=rotY;
        };
        barrier(12,-552,0); barrier(-12,-552,0); barrier(12,552,0); barrier(-12,552,0); barrier(18,-856,1.5708f); barrier(-18,-844,1.5708f);
    }
    // ===== 0.9.4 dynamic props (pushable street furniture) =====
    // Crates near warehouses/shops, barrels at the factory/garage, cones along
    // roads and the bridge, bins on the promenades. Spawned clear of doorways,
    // shop zones and the bridge driving lane so they never block missions.
    {
        const float crateSpots[12][2] = {{-646,-884},{-642,-880},{-654,-886},{-588,-844},{-584,-840},
            {-168,-604},{-172,-600},{-8,-846},{6,-846},{-90,-566},{96,-566},{-1142,-1304}};
        for (auto& s : crateSpots) addProp(s[0], s[1], 0);
        const float barrelSpots[10][2] = {{-662,-888},{-658,-892},{-666,-892},{-612,-842},{-616,-846},
            {-206,-566},{-202,-562},{152,-604},{-1144,-1338},{-1140,-1334}};
        for (auto& s : barrelSpots) addProp(s[0], s[1], 1);
        for (float z = -420; z <= 420; z += 105) { addProp(-6.8f, z, 2); addProp(6.8f, z + 52, 2); } // bridge cones
        const float coneSpots[10][2] = {{16,-540},{-28,-540},{34,540},{-22,540},{14,-866},{-16,-866},
            {-574,-850},{-606,-850},{436,570},{112,-606}};
        for (auto& s : coneSpots) addProp(s[0], s[1], 2);
        const float binSpots[12][2] = {{-44,-526},{44,-526},{-44,526},{44,526},{-132,-526},{132,526},
            {-60,-858},{60,-858},{-84,-574},{44,-594},{-28,624},{424,584}};
        for (auto& s : binSpots) addProp(s[0], s[1], 3);
        // a few beach props that can be knocked into the shallows (buoyancy demo)
        addProp(-120, 1548, 1); addProp(140, 1552, 0); addProp(60, 1544, 2);
        // pier-deck crates (can be pushed toward the water edge)
        addProp(-306, -470, 0); addProp(-294, 470, 0);
    }
    // outer boundary walls
    box({0,3,-1600}, {3000,6,2}, 0.4f,0.4f,0.42f);
    box({0,3,1700}, {3000,6,2}, 0.4f,0.4f,0.42f);
    box({-1500,3,50}, {2,6,3300}, 0.4f,0.4f,0.42f);
    box({1500,3,50}, {2,6,3300}, 0.4f,0.4f,0.42f);
    drivingIdx=-1;
}
void World::addProp(float x, float z, int kind) {
    Prop p; p.kind = kind; p.pos = {x, 0, z};
    // Deterministic pseudo-variation from position (no RNG state to sync).
    float h = std::fmod(std::abs(x * 0.37f + z * 0.73f), 1.0f);
    p.yaw = h * 3.14f;
    if (kind == 0) { p.half = {0.4f, 0.4f, 0.4f}; p.mass = 18 + h * 22; p.restitution = 0.25f;
        p.color[0] = 0.62f; p.color[1] = 0.47f; p.color[2] = 0.28f; }              // wooden crate
    else if (kind == 1) { p.half = {0.32f, 0.45f, 0.32f}; p.mass = 25; p.restitution = 0.35f;
        p.color[0] = 0.25f; p.color[1] = 0.4f; p.color[2] = 0.7f; }                 // barrel
    else if (kind == 2) { p.half = {0.22f, 0.35f, 0.22f}; p.mass = 3; p.restitution = 0.4f;
        p.color[0] = 0.95f; p.color[1] = 0.45f; p.color[2] = 0.1f; }                // traffic cone
    else { p.half = {0.35f, 0.5f, 0.35f}; p.mass = 12; p.restitution = 0.3f;
        p.color[0] = 0.2f; p.color[1] = 0.45f; p.color[2] = 0.3f; }                 // bin
    p.sleeping = true;
    props.push_back(p);
}
void World::updateProps(float dt, const std::vector<AABB>& cols, Vec3 playerPos, Vec3 playerVel,
                        const Vehicle* car) {
    // 0.9.4 prop physics: gravity, ground/wall AABB resolve with restitution,
    // ground friction, spin + tilt springs, water buoyancy, sleep. LOD: props
    // farther than 80m from the player are skipped entirely (zero per-frame
    // cost); the active set is capped by construction (~70 props in the world).
    const float GRAV = -22.0f;
    tickFrame++;
    AABB playerBox = AABB::fromCenterHalf({playerPos.x, playerPos.y + 0.9f, playerPos.z}, {0.45f, 0.9f, 0.45f});
    for (auto& p : props) {
        // 0.9.6 chunk tiers (supersedes the flat 80m LOD): UNLOADED chunks are
        // frozen in place (state preserved, resume on return); SEMI chunks
        // integrate every 4th frame with 4x dt; PERMANENT always integrates.
        ChunkTier tier = chunks.tierAtPos(p.pos.x, p.pos.z, playerPos.x, playerPos.z);
        if (!ChunkManager::shouldTick(tier, tickFrame)) continue;
        float pdt = ChunkManager::tickDt(tier, dt);
        float dx = p.pos.x - playerPos.x, dz = p.pos.z - playerPos.z;
        // --- interaction impulses (wake on contact) ---
        if (!car && p.box().overlaps(playerBox)) {
            float sp = std::sqrt(playerVel.x * playerVel.x + playerVel.z * playerVel.z);
            if (sp > 0.4f) {
                float push = sp * (18.0f / (p.mass + 10.0f));
                p.vel.x += playerVel.x / sp * push * 2.2f;
                p.vel.z += playerVel.z / sp * push * 2.2f;
                p.yawVel += (playerVel.x * dz - playerVel.z * dx) * 0.35f;
                p.tiltVX += playerVel.z * 0.22f; p.tiltVZ += -playerVel.x * 0.22f;
                if (p.kind == 2 && sp > 3.0f) p.tipTarget = 1.35f; // cones tip over and stay down
                p.sleeping = false; p.sleepT = 0;
            }
        }
        if (car && p.box().overlaps(car->box())) {
            float cs = car->vel.length();
            if (cs > 0.5f) {
                float f = (30.0f / (p.mass + 8.0f));
                p.vel.x += car->vel.x * f; p.vel.z += car->vel.z * f;
                p.vel.y += std::min(3.5f, cs * 0.18f);
                p.yawVel += (car->vel.x * dz - car->vel.z * dx) * 0.5f;
                p.tiltVX += car->vel.z * 0.4f; p.tiltVZ += -car->vel.x * 0.4f;
                if (p.kind == 2) p.tipTarget = 1.35f;
                p.sleeping = false; p.sleepT = 0;
            }
        }
        if (p.sleeping) continue;
        // --- integrate ---
        p.inWater = inWaterRect(p.pos.x, p.pos.z) && p.pos.y < WATER_Y + 0.1f;
        if (p.inWater) {
            // Buoyancy: spring toward floating depth + heavy damping (bobbing).
            float floatY = WATER_Y - p.half.y * 0.4f;
            p.vel.y += ((floatY - p.pos.y) * 14.0f - p.vel.y * 3.5f) * pdt;
            p.vel.x *= std::exp(-2.2f * pdt); p.vel.z *= std::exp(-2.2f * pdt);
        } else {
            p.vel.y += GRAV * pdt;
            p.vel.y = std::max(p.vel.y, -30.0f);
        }
        p.pos += p.vel * pdt;
        p.yaw += p.yawVel * pdt;
        p.yawVel *= std::exp(-2.5f * pdt);
        // Tilt springs back upright (cones with tipTarget settle lying down).
        float tipT = p.tipTarget;
        p.tiltVX += ((tipT - p.tiltX) * 26.0f - p.tiltVX * 6.0f) * pdt;
        p.tiltVZ += ((0.0f - p.tiltZ) * 26.0f - p.tiltVZ * 6.0f) * pdt;
        p.tiltX += p.tiltVX * pdt; p.tiltZ += p.tiltVZ * pdt;
        // --- ground (y=0 plane + solid tops under the prop) ---
        float gy = 0.0f;
        for (const auto& s : cols) {
            if (p.pos.x < s.min.x - p.half.x || p.pos.x > s.max.x + p.half.x) continue;
            if (p.pos.z < s.min.z - p.half.z || p.pos.z > s.max.z + p.half.z) continue;
            if (s.max.y <= p.pos.y + 0.5f && s.max.y > gy) gy = s.max.y;
        }
        bool grounded = false;
        if (p.pos.y <= gy) {
            p.pos.y = gy; grounded = true;
            if (p.vel.y < -0.9f) p.vel.y = -p.vel.y * p.restitution; // bounce
            else p.vel.y = 0;
            float fric = p.kind == 2 ? 3.5f : 5.0f; // cones slide a bit more
            p.vel.x *= std::exp(-fric * pdt); p.vel.z *= std::exp(-fric * pdt);
        }
        // --- walls: axis push-out with restitution on the normal component ---
        for (const auto& s : cols) {
            if (!p.box().overlaps(s)) continue;
            if (s.max.y <= p.pos.y + 0.05f) continue; // standing on it, handled above
            float px1 = p.box().max.x - s.min.x, px2 = s.max.x - p.box().min.x;
            float pz1 = p.box().max.z - s.min.z, pz2 = s.max.z - p.box().min.z;
            float m = std::min(std::min(px1, px2), std::min(pz1, pz2));
            if (m == px1) { p.pos.x -= px1; if (p.vel.x > 0) p.vel.x = -p.vel.x * p.restitution; }
            else if (m == px2) { p.pos.x += px2; if (p.vel.x < 0) p.vel.x = -p.vel.x * p.restitution; }
            else if (m == pz1) { p.pos.z -= pz1; if (p.vel.z > 0) p.vel.z = -p.vel.z * p.restitution; }
            else { p.pos.z += pz2; if (p.vel.z < 0) p.vel.z = -p.vel.z * p.restitution; }
            p.yawVel += 0.6f; // scrape spin
        }
        p.pos.x = clampf(p.pos.x, -1480, 1480); p.pos.z = clampf(p.pos.z, -1580, 1680);
        // --- sleep when settled ---
        float sp2 = p.vel.length();
        if (grounded && sp2 < 0.12f && std::abs(p.yawVel) < 0.1f) {
            p.sleepT += pdt;
            if (p.sleepT > 0.6f) { p.sleeping = true; p.vel = {}; p.yawVel = 0; }
        } else p.sleepT = 0;
    }
}
void World::update(float dt) {
    // 0.9.3: blood particles (gravity, short life) + decals (fade over ~20s)
    // 0.9.4: casings/debris/splash share the pool; solid kinds bounce on ground.
    for (auto& pt : particles) {
        if (pt.life<=0) continue;
        pt.life-=dt; pt.vel.y-=9.0f*dt; pt.pos+=pt.vel*dt; pt.spin+=dt*9.0f;
        if (pt.pos.y<0.05f) {
            pt.pos.y=0.05f;
            if (pt.kind==1 || pt.kind==2) { // casing / debris bounce + roll out
                if (pt.vel.y < -0.6f) { pt.vel.y = -pt.vel.y * 0.45f; pt.vel.x *= 0.7f; pt.vel.z *= 0.7f; }
                else { pt.vel = {}; pt.life = std::min(pt.life, 0.8f); }
            } else pt.vel={0,0,0};
        }
    }
    particles.erase(std::remove_if(particles.begin(),particles.end(),[](const Particle& q){ return q.life<=0; }),particles.end());
    for (auto& dc : decals) dc.life-=dt;
    decals.erase(std::remove_if(decals.begin(),decals.end(),[](const Decal& q){ return q.life<=0; }),decals.end());
    // 0.9.3: discarded items fly in an arc, land, and become pickup loot again
    // 0.9.4: they bounce (restitution 0.35) and roll out before settling.
    for (auto& t : tosses) {
        if (!t.active) continue;
        t.vel.y -= 14.0f * dt;
        t.pos += t.vel * dt;
        t.spin += dt * 7.0f;
        if (t.pos.y <= 0.35f) {
            if (t.vel.y < -1.6f) { t.pos.y = 0.35f; t.vel.y = -t.vel.y * 0.35f; t.vel.x *= 0.65f; t.vel.z *= 0.65f; }
            else {
                t.active = false;
                t.loot.pos = {t.pos.x, 0.6f, t.pos.z};
                t.loot.taken = false;
                loots.push_back(t.loot);
            }
        }
    }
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
        // 0.9.6 chunk tiers: traffic in UNLOADED chunks freezes in place
        // (state preserved, resumes on return); SEMI moves every 4th frame.
        ChunkTier vtier = chunks.tierAtPos(v.pos.x, v.pos.z, chunkPlayerPos.x, chunkPlayerPos.z);
        if (!ChunkManager::shouldTick(vtier, tickFrame)) continue;
        float vdt = ChunkManager::tickDt(vtier, dt);
        v.speed = v.type=="ferry"?8.0f:(v.type=="tram"?10.0f:12.0f);
        // 0.9.4 timetable feel: trams dwell 3s at stops, ferry dwells 4s at piers
        if (v.dwellT > 0) { v.dwellT -= vdt; v.speed = 0; }
        else if (v.type=="tram") {
            static const float stops[4] = {-360,-120,120,360};
            for (int si=0;si<4;si++) if (std::abs(v.pos.x-stops[si])<3.0f && v.lastStop!=si) { v.dwellT=3.0f; v.lastStop=si; v.speed=0; break; }
            if (std::abs(v.pos.x)>500) v.lastStop=-1;
        } else if (v.type=="ferry") {
            if (std::abs(std::abs(v.pos.z)-460.0f)<4.0f && v.lastStop!= (v.pos.z>0?1:0)) { v.dwellT=4.0f; v.lastStop=(v.pos.z>0?1:0); v.speed=0; }
        }
        v.pos.x += std::sin(v.yaw)*v.speed*vdt;
        v.pos.z += std::cos(v.yaw)*v.speed*vdt;
        // 0.9 route bounds per traffic type (tram: island shore; ferry: harbour crossing; cars: map)
        if(v.type=="tram"){ if(v.pos.x>520||v.pos.x<-520) v.yaw += 3.14159f; v.pos.x=clampf(v.pos.x,-540,540); v.pos.z=545; }
        else if(v.type=="ferry"){ if(v.pos.z>462||v.pos.z<-462) v.yaw += 3.14159f; v.pos.z=clampf(v.pos.z,-470,470); v.pos.x=-300; }
        else { if(v.pos.x>1450||v.pos.x<-1450||v.pos.z>1650||v.pos.z<-1550) v.yaw += 3.14159f;
               v.pos.x=clampf(v.pos.x,-1470,1470); v.pos.z=clampf(v.pos.z,-1570,1670); }
        v.wheelRot += v.speed*vdt*2.5f;
        // 0.9.5 traffic stops instead of passing through parked/player cars:
        // if the scripted move overlaps another vehicle, back out and dwell.
        if(v.speed>0){
            AABB tb=v.box();
            for(size_t j=0;j<vehicles.size();j++){
                if(j==i) continue;
                if(!tb.overlaps(vehicles[j].box())) continue;
                v.pos.x-=std::sin(v.yaw)*v.speed*vdt; v.pos.z-=std::cos(v.yaw)*v.speed*vdt;
                v.dwellT=std::max(v.dwellT,1.0f); v.speed=0;
                break;
            }
        }
    }
    // 0.9.5 pushed parked cars: a vehicle shoved by a collision keeps its
    // imparted velocity, rolls with friction, spins out, and stops against
    // statics (simple push-out, restitution). Traffic/driven cars excluded.
    {
        auto cols = colliders(false);
        for (size_t i=0;i<vehicles.size();i++){
            auto& v=vehicles[i];
            if(v.traffic || (int)i==drivingIdx) continue;
            float sp=std::sqrt(v.vel.x*v.vel.x+v.vel.z*v.vel.z);
            if(sp<0.05f && std::abs(v.yawVel)<0.02f){ v.vel={0,0,0}; v.yawVel=0; continue; }
            v.pos.x+=v.vel.x*dt; v.pos.z+=v.vel.z*dt; v.yaw+=v.yawVel*dt;
            float fr=std::exp(-1.1f*dt); v.vel.x*=fr; v.vel.z*=fr; v.yawVel*=std::exp(-1.6f*dt);
            v.wheelRot += v.fwdSpeed()*dt*2.5f;
            for(auto& s: cols){
                AABB b=v.box(); if(!b.overlaps(s)) continue;
                float px1=b.max.x-s.min.x, px2=s.max.x-b.min.x;
                float pz1=b.max.z-s.min.z, pz2=s.max.z-b.min.z;
                float m=std::min(std::min(px1,px2),std::min(pz1,pz2));
                Vec3 nrm{0,0,0};
                if(m==px1){ v.pos.x-=px1; nrm={-1,0,0}; } else if(m==px2){ v.pos.x+=px2; nrm={1,0,0}; }
                else if(m==pz1){ v.pos.z-=pz1; nrm={0,0,-1}; } else { v.pos.z+=pz2; nrm={0,0,1}; }
                float vn=v.vel.x*nrm.x+v.vel.z*nrm.z;
                if(vn<0){ v.vel.x-=nrm.x*vn*1.25f; v.vel.z-=nrm.z*vn*1.25f; }
            }
        }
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
    for (const auto& e : extraColliders) out.push_back(e); // 0.9.9 glTF props
    for (const auto& e : boundsColliders) out.push_back(e); // 0.9.9 flat world perimeter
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
void Vehicle::drive(float throttle, float steer, float brake, bool handbrake, float dt, float grip) {
    const float maxRev = -9.0f;
    grip = clampf(grip, 0.35f, 1.0f);
    // 0.9.4: velocity-vector model. `speed` (the 0.9.3 scalar) is kept as the
    // forward component so HUD/tests/reverse logic stay valid; vel carries the
    // lateral drift component. Sync vel from speed when a caller (host test /
    // traffic code) set speed directly with vel still zero.
    Vec3 f = fwdVec(), r = rightVec();
    float fwd = dot(vel, f), lat = dot(vel, r);
    if (vel.length() < 0.001f && std::abs(speed) > 0.001f) { fwd = speed; lat = 0; }
    // 0.9.3 acceleration curve kept (strong low-end, tapering at maxSpeed).
    float headroom = clampf(1.0f - fwd / maxSpeed, 0.0f, 1.0f);
    float accel = throttle * 10.0f * headroom;
    fwd += accel * dt;
    fwd -= fwd * 0.02f * dt; // mild aero drag (equilibrium ~92-97% of maxSpeed, host-tested)
    if (throttle == 0 && brake == 0) fwd -= (fwd > 0 ? 1.0f : (fwd < 0 ? -1.0f : 0.0f)) * 0.6f * dt; // rolling resistance
    // 0.9.3 reverse gear kept (brake at standstill = reverse, capped -9 m/s).
    // 0.9.4: wet roads lengthen braking (grip scales brake force).
    if (brake > 0) fwd -= (fwd > 0.3f ? 14.0f * grip : 7.0f) * brake * dt;
    if (handbrake) fwd -= fwd * 2.2f * dt;
    fwd = clampf(fwd, maxRev, maxSpeed);
    if (std::abs(fwd) < 0.05f && throttle == 0 && brake == 0) fwd = 0;
    // Tire grip: lateral velocity decays toward the heading at a rate set by
    // grip; handbrake nearly kills lateral grip -> the car slides/drifts and
    // extra yaw is fed in. Rain (grip<1) makes slides longer (documented).
    float latGrip = handbrake ? 1.1f : 7.5f * grip;
    lat *= std::exp(-latGrip * dt);
    if (std::abs(lat) < 0.02f) lat = 0;
    steerVis = steer * 0.5f;
    float turn = steer * clampf(fwd / 6.0f, -1.0f, 1.0f) * (handbrake ? 1.9f : 1.1f);
    // Steering at speed also scrubs a little lateral velocity in (turn-in feel).
    lat += -steer * clampf(std::abs(fwd) / 18.0f, 0.0f, 1.0f) * (handbrake ? 2.2f : 0.55f) * dt * 4.0f;
    yawVel *= std::exp(-3.0f * dt); // collision spin decays (tires regain grip)
    yaw += (turn + yawVel) * dt;
    f = fwdVec(); r = rightVec();
    vel = f * fwd + r * lat;
    speed = fwd;
    pos.x += vel.x * dt;
    pos.z += vel.z * dt;
    wheelRot += fwd * dt * 2.5f;
    // Suspension (spring-damper): pitch from longitudinal accel (nose lifts on
    // throttle, dives on brake), roll from steering load, bounce from ground
    // height changes (curbs/steps sampled into groundY by Engine).
    float longAccel = dt > 0 ? (fwd - prevFwd) / dt : 0;
    prevFwd = fwd;
    float pitchT = clampf(longAccel * 0.0045f, -0.07f, 0.07f);
    float rollT = clampf(-steer * clampf(std::abs(fwd) / 22.0f, 0.0f, 1.0f) * 0.055f + lat * 0.004f, -0.09f, 0.09f);
    auto spring = [&](float& x, float& v, float target, float k, float c) {
        v += ((target - x) * k - v * c) * dt; x += v * dt;
    };
    spring(suspPitch, suspPitchV, pitchT, 55.0f, 9.0f);
    spring(suspRoll, suspRollV, rollT, 55.0f, 9.0f);
    // Vertical: body follows groundY with a soft spring; sudden ground steps
    // (curb up/down) overshoot -> visible bounce. pos.y is the body offset.
    float yT = groundY;
    suspYV += ((yT - suspY) * 70.0f - suspYV * 11.0f) * dt;
    suspY += suspYV * dt;
    pos.y = suspY;
    pos.x = clampf(pos.x, -1480, 1480); pos.z = clampf(pos.z, -1580, 1680); // 0.9 HK map bounds
}
}
