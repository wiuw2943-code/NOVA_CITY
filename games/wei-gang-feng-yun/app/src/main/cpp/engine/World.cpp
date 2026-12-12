#include "World.h"
#include "LaneRule.h" // HK slice 2: left-hand traffic + taxi zones
#include "InteriorRule.h" // HK slice 3: first-floor interior module rules
#include "ShopHours.h" // HK slice 4: shop hours + rush factor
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
    int style = std::abs((int)(x*3.0f + z*7.0f)) % 8; // NEXT-GEN: 6=tong-lau, 7=public housing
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
    if (style==1||style==2||style==3||style==6||style==7) {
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
    if (style==1||style==2||style==3||style==6||style==7) {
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
    if (style==6) { // NEXT-GEN tong-lau: arcade colonnade + roller shutter + laundry poles + rooftop squatter hut + stains
        for (int pi=-1; pi<=1; pi++) box({x + pi*w*0.38f, 1.6f, z + d/2 + 1.3f}, {0.35f, 3.2f, 0.35f}, r*0.9f, g*0.9f, b*0.9f); // arcade pillars (collide)
        box({x, 3.35f, z + d/2 + 0.65f}, {w+0.4f, 0.3f, 1.9f}, r*0.88f, g*0.88f, b*0.88f, false); // arcade slab
        for (int si=0; si<5; si++) box({x - w/4, 0.35f+si*0.42f, z + d/2 + 0.28f}, {w*0.34f, 0.34f, 0.06f}, 0.62f, 0.64f, 0.66f, false); // roller shutter slats
        box({x + w/2 + 0.7f, h*0.45f, z}, {1.4f, h*0.9f, 2.2f}, r*0.85f, g*0.85f, b*0.85f, false); // side stair tower (visual)
        box({x + w/5, h + 1.0f, z - d/5}, {2.6f, 2.0f, 2.2f}, 0.55f, 0.5f, 0.45f, false); // rooftop squatter hut
        boxR({x + w/5, h + 2.2f, z - d/5}, {3.0f, 0.12f, 2.6f}, 0.4f, 0.36f, 0.3f, 0.3f, 0);
        for (float fy=4.2f; fy<h-1.2f; fy+=5.8f) { // laundry poles + cloth (hash-varied colours)
            box({x - w/5, fy, z + d/2 + 0.9f}, {0.05f, 0.05f, 1.6f}, 0.75f, 0.65f, 0.45f, false);
            float cc = std::abs((int)(x+fy))%3==0?0.85f:std::abs((int)(x+fy))%3==1?0.3f:0.45f;
            box({x - w/5, fy-0.45f, z + d/2 + 1.15f}, {0.9f, 0.8f, 0.05f}, cc, cc*0.7f, 0.85f-cc*0.4f, false);
            box({x - w/5, fy-1.1f, z + d/2 + 0.24f}, {0.5f, 1.6f, 0.03f}, 0.35f, 0.35f, 0.33f, false); // water stain streak
        }
    }
    if (style==7) { // NEXT-GEN public housing: corridor balcony strips + laundry + podium
        for (float fy=3.4f; fy<h-0.9f; fy+=2.9f) {
            box({x, fy-1.05f, z + d/2 + 0.55f}, {w*0.92f, 0.12f, 1.1f}, 0.6f, 0.6f, 0.58f, false); // corridor slab
            box({x, fy-0.55f, z + d/2 + 1.05f}, {w*0.92f, 0.85f, 0.06f}, 0.4f, 0.42f, 0.45f, false); // railing
            box({x + w/4, fy-0.5f, z + d/2 + 0.75f}, {1.1f, 0.75f, 0.05f}, 0.8f, 0.75f, 0.7f, false); // laundry on corridor
        }
        box({x, 1.6f, z + d/2 + 1.6f}, {w+2.0f, 3.2f, 3.2f}, r*0.8f, g*0.8f, b*0.8f); // ground podium (collider)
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
    // HK slice 3: ONE residential floor above the ground shop (InteriorRule).
    // Generation-time LOD cap: only detailed-district buildings (withDoor)
    // with enough height get an interior; street-row/far buildings stay
    // facade-only. Stairs reuse the footbridge pattern (0.32m rises,
    // collider treads, Physics STEP_H climbs them). House type by position
    // hash: 0 subdivided （劏房）, 1 normal two-room （居屋）.
    if (withDoor && h >= 6.0f) {
        int htype = interiorHouseType(x, z, style);
        float slabTop = INTERIOR_FLOOR_Y; // 3.2
        // Floor slab (stairwell strip along the east wall left open).
        box({x - 0.75f, slabTop - 0.09f, z}, {w - 1.8f, 0.18f, d - 0.6f}, 0.6f, 0.55f, 0.48f);
        // Straight stair flight: front (low) -> back (high), east strip.
        float sx = x + w/2 - 0.975f;
        int nsteps = interiorStairSteps();
        for (int si = 0; si < nsteps; si++)
            box({sx, 0.16f + si * INTERIOR_STAIR_RISE, z + d/2 - 1.7f - si * 0.82f},
                {1.1f, 0.32f, 0.9f}, 0.55f, 0.52f, 0.48f);
        // Partition walls on the slab (door gaps left open, no door panels).
        float ix0 = x - w/2 + 0.3f, ix1 = x + w/2 - 1.65f;
        float iz0 = z - d/2 + 0.3f, iz1 = z + d/2 - 0.3f;
        float midX = (ix0 + ix1) * 0.5f, D = iz1 - iz0;
        float py = slabTop + 1.05f; // wall centre (2.1m walls)
        auto pwall = [&](float cx, float cz, float sx2, float sz2) {
            box({cx, py, cz}, {sx2, 2.1f, sz2}, 0.82f, 0.78f, 0.7f);
        };
        // Vertical divider with a doorway gap.
        float gapZ0 = iz0 + D * 0.62f, gapZ1 = iz0 + D * 0.72f;
        pwall(midX, (iz0 + gapZ0) * 0.5f, 0.12f, gapZ0 - iz0);
        pwall(midX, (gapZ1 + iz1) * 0.5f, 0.12f, iz1 - gapZ1);
        if (htype == 0) { // subdivided: 4 small rooms
            float hz1 = iz0 + D / 3.0f, hz2 = iz0 + D * 2.0f / 3.0f;
            pwall((ix0 + midX) * 0.5f - 0.3f, hz1, (midX - ix0) - 0.6f, 0.12f);
            pwall((ix0 + midX) * 0.5f - 0.3f, hz2, (midX - ix0) - 0.6f, 0.12f);
            pwall((midX + ix1) * 0.5f + 0.3f, (iz0 + iz1) * 0.5f, (ix1 - midX) - 0.6f, 0.12f);
        } else { // normal two-room: one cross wall (living + 2 rooms)
            float hz = iz0 + D * 0.5f;
            pwall((ix0 + midX) * 0.5f - 0.3f, hz, (midX - ix0) - 0.6f, 0.12f);
        }
        // Minimal furniture (visual only): beds + tables per room band.
        float fy2 = slabTop + 0.2f;
        box({ix0 + 1.1f, fy2, iz0 + 0.8f}, {1.8f, 0.4f, 0.85f}, 0.5f, 0.42f, 0.6f, false); // bed
        box({ix1 - 1.1f, fy2, iz1 - 0.8f}, {1.8f, 0.4f, 0.85f}, 0.6f, 0.5f, 0.4f, false); // bed
        box({midX - 1.2f, fy2 + 0.05f, (iz0 + iz1) * 0.5f}, {0.9f, 0.5f, 0.6f}, 0.55f, 0.42f, 0.28f, false); // table
        if (htype == 0) box({ix0 + 1.1f, fy2, iz1 - 0.8f}, {1.8f, 0.4f, 0.85f}, 0.45f, 0.55f, 0.5f, false); // extra bed
    }
    if (withDoor) {
        Door dr; dr.hinge = {x - 0.55f, 0, z + d/2}; dr.name = name;
        doors.push_back(dr);
        // HK slice 4: roller shutter over the shop door (state toggled by
        // ShopHours; geometry matches the style-6 shutter slats).
        ShopShutter sh; sh.pos = {x, 1.1f, z + d/2 + 0.30f};
        sh.kind = shopKindFromName(name);
        shutters.push_back(sh);
    }
}
void World::build() {
    houseCount=0;
    buildHongKong(); // NEXT-GEN base: Hong Kong city only (flat/arena removed 2026-12-05)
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
    boxes.clear(); doors.clear(); vehicles.clear(); peds.clear(); loots.clear(); shops.clear(); shutters.clear(); lamps.clear(); trafficLights.clear();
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
    // Map round 2026-12-05: Kowloon-east NS road (estate/hospital/school),
    // estate access EW (green-taxi z=-1000 line), island-west NS (port).
    // Matching nodes added in NavGraph buildHongKongNavGraph().
    box({1000,0.01f,-1050}, {10,0.04f,1100}, 0.13f,0.13f,0.14f, false);
    box({900,0.01f,-1000}, {1000,0.04f,10}, 0.13f,0.13f,0.14f, false);
    box({-1000,0.01f,1050}, {10,0.04f,1100}, 0.13f,0.13f,0.14f, false);
    // Map-completion slice 1: airport access spur X=1100 (Z 1150..1220).
    // Matching nodes in NavGraph buildHongKongNavGraph().
    box({1100,0.01f,1185}, {10,0.04f,70}, 0.13f,0.13f,0.14f, false);
    // Map-completion slice 2: south ring highway Z=1450 (X -1000..1400, 14m
    // wide) + east link X=1400 (Z 1150..1450). Ground ring is fully
    // drivable; the elevated interchange deck below is player-walkable
    // only (vehicle collision box is pinned at y=0 in Engine, so cars
    // pass under the deck at grade — documented, not faked).
    box({200,0.01f,1450}, {2400,0.04f,14}, 0.12f,0.12f,0.13f, false);
    box({1400,0.01f,1300}, {10,0.04f,300}, 0.13f,0.13f,0.14f, false);
    for(float rx=-980;rx<=1380;rx+=40) box({rx,0.05f,1450}, {4,0.02f,0.3f}, 0.9f,0.9f,0.85f, false); // ring centre dashes
    // Map-completion slice 3: island-east NS road X=1200 (Z 500..1150),
    // continuous through the tunnel hill (road box is non-collider).
    box({1200,0.01f,825}, {10,0.04f,650}, 0.13f,0.13f,0.14f, false);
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
    sign(0,4.4f,-854.8f, 7,1.6f, 16); sign(-40,4.2f,-874.8f, 7,1.6f, 0); // 16 = 槍店 (story round)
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
    // ===== NEXT-GEN: Bihu lake scenic area (north-center Kowloon, 2026-12-05) =====
    // Center (-150,-1000), water 240x110. Follows user's planning poster (lake north-center).
    box({-150,0.015f,-1000}, {264,0.03f,134}, 0.86f,0.76f,0.55f, false);   // sandy shore
    box({-150,0.02f,-1000}, {240,0.05f,110}, 0.10f,0.45f,0.62f, false);    // lake water
    boxes.back().emissive=0.25f; boxes.back().tex=0; boxes.back().mat=4;   // water material
    // promenade ring (walkable, near-flush)
    box({-150,0.03f,-1062}, {272,0.06f,8}, 0.55f,0.54f,0.52f, false);
    box({-150,0.03f,-938}, {272,0.06f,8}, 0.55f,0.54f,0.52f, false);
    box({-284,0.03f,-1000}, {8,0.06f,132}, 0.55f,0.54f,0.52f, false);
    box({-16,0.03f,-1000}, {8,0.06f,132}, 0.55f,0.54f,0.52f, false);
    // small island with tree
    box({-190,0.25f,-1010}, {22,0.5f,14}, 0.45f,0.6f,0.3f);
    box({-190,2.2f,-1010}, {0.35f,4.4f,0.35f}, 0.45f,0.36f,0.26f);
    box({-190,5.2f,-1010}, {5.5f,2.2f,5.5f}, 0.25f,0.55f,0.25f, false);
    // wooden pier from south shore
    box({-110,0.3f,-962}, {6,0.3f,36}, 0.5f,0.42f,0.3f);
    for(int i=0;i<4;i++){ box({-112.6f,0.15f,-976+i*9.0f}, {0.3f,0.5f,0.3f}, 0.4f,0.33f,0.24f, false); box({-107.4f,0.15f,-976+i*9.0f}, {0.3f,0.5f,0.3f}, 0.4f,0.33f,0.24f, false); }
    // pavilion on south shore (4 pillars + roof)
    for(int dx=-1;dx<=1;dx+=2) for(int dz=-1;dz<=1;dz+=2) box({-150+dx*3.2f,1.6f,-928+dz*3.2f}, {0.35f,3.2f,0.35f}, 0.6f,0.2f,0.16f);
    box({-150,3.4f,-928}, {9,0.25f,9}, 0.35f,0.4f,0.38f, false);
    boxR({-150,4.3f,-928}, {7,0.18f,7}, 0.3f,0.36f,0.34f, 0, 0.785f);
    box({-150,0.35f,-928}, {5,0.7f,1.2f}, 0.5f,0.42f,0.3f); // pavilion bench block
    // benches + lamps around promenade
    for(float bx=-260;bx<=-40;bx+=36){ box({bx,0.3f,-940}, {2.4f,0.5f,0.6f}, 0.5f,0.42f,0.3f); lamps.push_back({bx+14,4.5f,-941}); lamps.push_back({bx+14,4.5f,-1059}); }
    // shore trees (simple trunk+canopy, trunks collide)
    for(float tx=-270;tx<=-30;tx+=30){ if(std::abs(tx+110)<8) continue; box({tx,2.0f,-1070}, {0.3f,4.0f,0.3f}, 0.45f,0.36f,0.26f); box({tx,5.0f,-1070}, {4.5f,2.0f,4.5f}, 0.25f,0.55f,0.25f, false); }
    // rocks on shore
    for(int i=0;i<10;i++){ float rx=-265+i*26.0f; box({rx,0.35f,-1052}, {1.6f,0.7f,1.3f}, 0.5f,0.5f,0.52f, false); }
    sign(-150,2.6f,-932.5f, 6,1.4f, 5); // lake name sign (generic sign texture)
    // ===== NEXT-GEN: Sports centre (island center-south, 2026-12-05) =====
    // Center (-450,960), 220x160. Pitch + running track + 4-side stepped stands.
    box({-450,0.02f,960}, {226,0.04f,166}, 0.5f,0.5f,0.52f, false);        // plaza slab
    box({-450,0.04f,960}, {150,0.05f,100}, 0.62f,0.25f,0.18f, false);      // running track (red)
    box({-450,0.06f,960}, {118,0.05f,72}, 0.25f,0.55f,0.25f, false);       // pitch (green)
    box({-450,0.09f,960}, {0.4f,0.02f,72}, 0.95f,0.97f,1.0f, false);       // centre line
    box({-450,0.09f,960}, {20,0.02f,0.4f}, 0.95f,0.97f,1.0f, false);       // centre spot line
    // stepped stands: 4 tiers each side (solid, walkable steps 0.45m)
    for(int tier=0;tier<4;tier++){ float y=0.45f+tier*0.9f, off=tier*2.2f;
        box({-450,y,960-58-off}, {170,0.9f,2.2f}, 0.55f+tier*0.05f,0.56f,0.58f);  // north stand
        box({-450,y,960+58+off}, {170,0.9f,2.2f}, 0.55f+tier*0.05f,0.56f,0.58f);  // south stand
        box({-450-83-off,y,960}, {2.2f,0.9f,110}, 0.55f+tier*0.05f,0.56f,0.58f);  // west stand
        box({-450+83+off,y,960}, {2.2f,0.9f,110}, 0.55f+tier*0.05f,0.56f,0.58f);  // east stand
    }
    // outer wall + entrance gate (south, gap in middle)
    box({-450,2.2f,1041}, {226,4.4f,1.2f}, 0.7f,0.68f,0.65f);
    box({-450,2.2f,879}, {226,4.4f,1.2f}, 0.7f,0.68f,0.65f);
    box({-563,2.2f,960}, {1.2f,4.4f,163}, 0.7f,0.68f,0.65f);
    box({-337,2.2f,960}, {1.2f,4.4f,163}, 0.7f,0.68f,0.65f);
    box({-450,5.2f,1041}, {30,1.2f,2.0f}, 0.15f,0.35f,0.6f, false);        // gate canopy
    sign(-450,4.6f,1042.2f, 12,1.8f, 3, 3.14159f);                          // sports centre sign
    // floodlight poles at 4 corners
    for(int dx=-1;dx<=1;dx+=2) for(int dz=-1;dz<=1;dz+=2){
        box({-450+dx*95.0f,9.0f,960+dz*68.0f}, {0.5f,18.0f,0.5f}, 0.4f,0.42f,0.45f);
        box({-450+dx*95.0f,18.5f,960+dz*68.0f}, {4.0f,1.6f,0.4f}, 0.85f,0.87f,0.8f, false);
        lamps.push_back({-450+dx*95.0f,18.0f,960+dz*68.0f});
    }
    // goals at both ends of pitch
    for(int dx=-1;dx<=1;dx+=2){ box({-450+dx*58.0f,1.2f,960}, {0.3f,2.4f,7.3f}, 0.92f,0.93f,0.95f, false); box({-450+dx*58.0f,2.5f,960}, {0.3f,0.3f,7.3f}, 0.92f,0.93f,0.95f, false); }
    // ===== NEXT-GEN: public housing estate (Kowloon east, 2026-12-05) =====
    // 4 standard slab blocks in a row + podium shops + playground. Colours vary per block.
    box({950,0.02f,-1020}, {300,0.04f,150}, 0.5f,0.52f,0.5f, false); // estate plaza
    building(850,-1040, 42,16, 45, 0.72f,0.68f,0.6f, true, "公屋");
    building(920,-1040, 42,16, 45, 0.6f,0.68f,0.72f, true, "公屋");
    building(990,-1040, 42,16, 45, 0.75f,0.62f,0.55f, true, "公屋");
    building(1060,-1040, 42,16, 45, 0.65f,0.72f,0.62f, true, "公屋");
    box({950,0.05f,-975}, {90,0.06f,40}, 0.3f,0.55f,0.28f, false);   // playground green
    box({950,1.2f,-975}, {6,2.4f,1.2f}, 0.85f,0.5f,0.2f);            // slide block (collider)
    box({925,0.6f,-985}, {8,1.2f,1.0f}, 0.5f,0.42f,0.3f);            // bench row
    box({975,0.6f,-985}, {8,1.2f,1.0f}, 0.5f,0.42f,0.3f);
    sign(950,3.2f,-948.5f, 10,1.6f, 2, 3.14159f);                     // estate sign
    // ===== Map round 2026-12-05: Kowloon-east public district (hospital + school) =====
    // Per NOVA_WORLD_MAP_总体规划 first missing district (X 600..1200, Z -1200..-800),
    // shifted east of the estate so blocks do not overlap. Sites in MapSites.h.
    box({1240,0.02f,-950}, {220,0.04f,280}, 0.52f,0.53f,0.51f, false); // district plaza slab
    building(1240,-1020, 34,18, 24, 0.88f,0.87f,0.85f, true, "醫院");   // hospital (white)
    // red cross on the hospital front (geometry, no texture needed)
    box({1240,17.5f,-1010.8f}, {1.6f,5.2f,0.15f}, 0.9f,0.12f,0.12f, false);
    box({1240,17.5f,-1010.8f}, {5.2f,1.6f,0.15f}, 0.9f,0.12f,0.12f, false);
    boxes.back().emissive=0.5f; boxes.back().tex=0;
    box({1240,4.6f,-1008.5f}, {14,0.25f,4.5f}, 0.85f,0.85f,0.83f, false); // ambulance canopy
    sign(1240,5.6f,-1010.7f, 8,1.6f, 1);                                  // 藥房 neon (closest existing)
    building(1240,-880, 26,15, 12, 0.8f,0.72f,0.55f, true, "學校");     // school
    box({1240,0.04f,-845}, {70,0.05f,26}, 0.62f,0.25f,0.18f, false);    // school playground (red)
    box({1215,4.5f,-862}, {0.18f,9.0f,0.18f}, 0.7f,0.7f,0.72f);          // flag pole
    box({1216.2f,8.4f,-862}, {2.2f,1.3f,0.06f}, 0.85f,0.15f,0.15f, false); // flag
    boxes.back().emissive=0.35f; boxes.back().tex=0;
    // ===== Map round 2026-12-05: container port (island SW, per planning docs) =====
    // Quay + container stacks + 2 gantry cranes + warehouse + customs.
    // Site port_sw (-1150,1220) in MapSites.h; access via Z=1150 EW + X=-1000 NS.
    box({-1180,0.02f,1220}, {520,0.04f,420}, 0.45f,0.46f,0.47f, false); // port apron slab
    { // container stacks: 4 rows x 8, 2-3 high, hash colours (collide)
        const float cc[5][3]={{0.75f,0.25f,0.15f},{0.15f,0.35f,0.7f},{0.2f,0.55f,0.3f},{0.85f,0.55f,0.15f},{0.5f,0.5f,0.55f}};
        for(int row=0;row<4;row++) for(int col=0;col<8;col++){
            float cx=-1380+col*38.0f, cz=1080+row*52.0f;
            int high=2+((row*8+col)%2);
            for(int lv=0;lv<high;lv++){
                const float* c=cc[(row*3+col+lv)%5];
                box({cx,1.3f+lv*2.6f,cz}, {12,2.6f,2.4f}, c[0],c[1],c[2]);
            }
        }
    }
    for(int gi=0;gi<2;gi++){ // gantry cranes over the stack rows
        float gx=-1300+gi*260.0f;
        box({gx-14,9,1155}, {1.2f,18,1.2f}, 0.8f,0.5f,0.15f);
        box({gx+14,9,1155}, {1.2f,18,1.2f}, 0.8f,0.5f,0.15f);
        box({gx-14,9,1195}, {1.2f,18,1.2f}, 0.8f,0.5f,0.15f);
        box({gx+14,9,1195}, {1.2f,18,1.2f}, 0.8f,0.5f,0.15f);
        box({gx,18.6f,1175}, {34,1.6f,46}, 0.85f,0.55f,0.18f, false); // boom bridge
        box({gx,15.5f,1175}, {12.4f,2.6f,2.6f}, 0.15f,0.35f,0.7f, false); // hanging container
        box({gx,17.3f,1175}, {0.15f,1.2f,0.15f}, 0.2f,0.2f,0.22f, false);  // cable
    }
    building(-1150,1220, 30,18, 9, 0.6f,0.52f,0.45f, true, "貨倉");    // warehouse (port_sw site)
    building(-970,1060, 16,12, 8, 0.7f,0.72f,0.75f, true, "海關");     // customs office
    sign(-1150,5.2f,1229.2f, 9,1.8f, 5);
    sign(-970,4.4f,1066.2f, 7,1.6f, 11);
    // ===== Map round 2026-12-05: island gun shop + police (GTA-style gun access, south) =====
    // North gun shop (Mong Kok 0,-860) + north police (TST 120,-600) already exist;
    // these give the island side the same pair. Sites in MapSites.h.
    // Sign texture: dedicated 槍店 neon id 16 (story round Signs.h regen).
    building(230,640, 12,10, 7, 0.55f,0.5f,0.48f, true, "槍店");        // gun shop (Central)
    box({226,1.3f,635.4f}, {3.2f,2.6f,0.35f}, 0.2f,0.2f,0.24f);         // gun display rack (west wall)
    box({234,1.3f,635.4f}, {3.2f,2.6f,0.35f}, 0.2f,0.2f,0.24f);         // gun display rack (east wall)
    box({230,0.5f,638.5f}, {4.5f,1.0f,0.8f}, 0.3f,0.28f,0.3f);          // display counter
    sign(230,4.4f,645.2f, 7,1.6f, 16); // 槍店 neon (story round)
    building(540,640, 14,11, 7, 0.62f,0.66f,0.72f, true, "警局");       // police (Wan Chai)
    box({540,5.4f,645.7f}, {6,1.1f,0.15f}, 0.15f,0.3f,0.75f, false);    // police blue board
    boxes.back().emissive=0.7f; boxes.back().tex=0;
    // ===== Map round 2026-12-05: marina (south coast, per planning docs) =====
    // Pier deck into the south sea + 3 moored yachts (hull/cabin/mast).
    // Site marina_s (-200,1590) in MapSites.h. Massing already skips gz>1480.
    box({-200,0.3f,1615}, {8,0.35f,110}, 0.5f,0.42f,0.3f);              // marina pier deck
    for(int i=0;i<6;i++){ box({-203.6f,0.15f,1570+i*18.0f}, {0.3f,0.5f,0.3f}, 0.4f,0.33f,0.24f, false);
                          box({-196.4f,0.15f,1570+i*18.0f}, {0.3f,0.5f,0.3f}, 0.4f,0.33f,0.24f, false); }
    for(int yi=0;yi<3;yi++){ float yx=-216+yi*16.0f, yz=1625+yi*8.0f;
        box({yx,0.55f,yz}, {3.2f,1.1f,11}, 0.92f,0.92f,0.9f);            // yacht hull
        box({yx,1.45f,yz-1.0f}, {2.4f,0.9f,5.5f}, 0.85f,0.86f,0.85f, false); // cabin
        box({yx,4.6f,yz+1.5f}, {0.12f,6.5f,0.12f}, 0.7f,0.7f,0.72f, false);  // mast
        box({yx,0.25f,yz-6.2f}, {2.0f,0.5f,1.6f}, 0.3f,0.5f,0.75f, false);   // bow wedge
    }
    box({-200,2.0f,1568}, {10,4.0f,6}, 0.8f,0.78f,0.72f);               // marina clubhouse (solid)
    box({-200,4.3f,1568}, {11,0.25f,7}, 0.15f,0.4f,0.55f, false);       // clubhouse roof
    sign(-200,3.0f,1571.2f, 6,1.4f, 4);
    // ===== Story round 2026-12-05: mainland-side smuggling prep (north edge) =====
    // Small shore cluster off the X=-400 road: prep spawn (-430,-1450),
    // snakehead shed (-370,-1380), boarding boat (-460,-1520). Sites in
    // MapSites.h; massing exclusion below keeps random blocks out.
    building(-370,-1380, 8,7, 3.5f, 0.55f,0.48f,0.4f, true, "蛇頭窩"); // snakehead shed (enterable)
    box({-460,0.5f,-1520}, {3.0f,1.0f,10}, 0.35f,0.3f,0.25f);            // smuggler boat hull
    box({-460,1.3f,-1521}, {2.2f,0.8f,4.5f}, 0.5f,0.45f,0.38f, false);   // boat cabin
    box({-460,0.25f,-1526.2f}, {1.8f,0.5f,1.6f}, 0.3f,0.28f,0.24f, false);// bow wedge
    for(int i=0;i<4;i++) box({-448+i*5.0f,0.4f,-1508}, {1.4f,0.8f,1.4f}, 0.6f,0.5f,0.32f); // crates by the shore
    box({-430,0.3f,-1442}, {6,0.6f,3}, 0.5f,0.42f,0.3f);                 // prep-area platform
    // ===== Map-completion slice 1: international airport (island SE) =====
    // Site per NOVA_WORLD_MAP_总体规划 §三.9 (SE reclamation X 900..1400,
    // Z 1200..1500). The v2 poster put it on the Kowloon-east waterfront,
    // but that strip now carries the X=1000 road + hospital district, so
    // the SE site (only massing there) is used. Terminal centre
    // (1060,1245) = MapSites "airport". Runway X 950..1350, Z 1310..1350.
    // All ground slabs are non-collider like roads; buildings/tower/plane
    // collide. Apron/runway tops step up 0.04/0.05/0.06 to avoid z-fighting.
    box({1130,0.02f,1285}, {460,0.04f,50}, 0.5f,0.51f,0.52f, false);    // apron slab
    box({1100,0.025f,1295}, {24,0.05f,90}, 0.42f,0.43f,0.44f, false);   // taxiway apron->runway
    box({1150,0.03f,1330}, {400,0.06f,40}, 0.12f,0.12f,0.13f, false);   // runway (asphalt tex)
    for(float rx=970;rx<=1330;rx+=30) box({rx,0.075f,1330}, {10,0.02f,0.8f}, 0.92f,0.92f,0.9f, false); // centre dashes
    for(int ti=-2;ti<=2;ti++){ box({962,0.075f,1330+ti*6.0f}, {14,0.02f,2.4f}, 0.92f,0.92f,0.9f, false);
                               box({1338,0.075f,1330+ti*6.0f}, {14,0.02f,2.4f}, 0.92f,0.92f,0.9f, false); } // thresholds
    for(float rx=960;rx<=1340;rx+=40){ box({rx,0.25f,1312}, {0.4f,0.5f,0.4f}, 1.0f,0.85f,0.4f, false); boxes.back().emissive=0.8f; boxes.back().tex=0;
                                       box({rx,0.25f,1348}, {0.4f,0.5f,0.4f}, 1.0f,0.85f,0.4f, false); boxes.back().emissive=0.8f; boxes.back().tex=0; } // edge lights
    building(1060,1245, 70,40, 12, 0.72f,0.74f,0.76f, true, "機場");    // terminal (door+interior via building())
    box({1060,3.4f,1268}, {20,0.25f,5}, 0.2f,0.4f,0.65f, false);        // terminal door canopy
    sign(1060,10.6f,1265.3f, 12,1.6f, 18);                              // 機場 neon (Signs.h id 18)
    box({1180,14,1285}, {6,28,6}, 0.6f,0.62f,0.65f);                    // control tower shaft
    box({1180,30,1285}, {11,4,11}, 0.45f,0.6f,0.72f); boxes.back().mat=1; // tower cab (glass)
    box({1180,32.4f,1285}, {12,0.5f,12}, 0.25f,0.27f,0.3f, false);      // tower roof
    box({1180,33.2f,1285}, {0.5f,1.2f,0.5f}, 1.0f,0.2f,0.2f, false); boxes.back().emissive=1.0f; boxes.back().tex=0; // beacon
    // parked airliner on the apron (nose north, clear of the taxiway)
    box({1020,2.2f,1288}, {4,3.2f,30}, 0.92f,0.92f,0.9f);               // fuselage
    box({1020,1.8f,1271}, {3,2.2f,4}, 0.9f,0.9f,0.88f, false);          // nose
    box({1020,1.6f,1292}, {26,0.4f,4.5f}, 0.7f,0.72f,0.75f, false);     // wings
    box({1012,0.9f,1292}, {1.6f,1.4f,3}, 0.5f,0.52f,0.55f, false);      // engine L
    box({1028,0.9f,1292}, {1.6f,1.4f,3}, 0.5f,0.52f,0.55f, false);      // engine R
    box({1020,5.2f,1300}, {0.4f,3.4f,4}, 0.8f,0.2f,0.15f, false);       // tail fin
    box({945,1.5f,1285}, {6,3,6}, 0.75f,0.7f,0.6f);                     // fuel tank A
    box({955,1.5f,1298}, {6,3,6}, 0.7f,0.66f,0.58f);                    // fuel tank B
    lamps.push_back({1040,4.5f,1272}); lamps.push_back({1080,4.5f,1272}); // terminal front lamps
    box({1040,2.2f,1272}, {0.18f,4.4f,0.18f}, 0.3f,0.3f,0.32f); box({1040,4.5f,1272}, {0.5f,0.25f,0.5f}, 1.0f,0.95f,0.7f, false);
    box({1080,2.2f,1272}, {0.18f,4.4f,0.18f}, 0.3f,0.3f,0.32f); box({1080,4.5f,1272}, {0.5f,0.25f,0.5f}, 1.0f,0.95f,0.7f, false);
    // ===== Map-completion slice 2: elevated interchange (300,1450) =====
    // EW deck (top y=6.3) over the X=300 NS road, 3 stepped ramps (0.525m
    // rises, player STEP_H=1.02 climbs them). Ramps sit NORTH of the ring
    // road band (Z 1443..1457) so ground traffic is never blocked; deck
    // underside y=6.0 clears the vehicle collision box (top 1.2).
    box({300,6.15f,1450}, {400,0.3f,12}, 0.55f,0.56f,0.58f);              // elevated deck
    box({300,6.32f,1450}, {400,0.04f,0.3f}, 0.9f,0.9f,0.85f, false);      // deck centre line
    box({300,6.8f,1455.8f}, {400,1.0f,0.3f}, 0.5f,0.52f,0.55f);           // south barrier
    box({204,6.8f,1444.2f}, {208,1.0f,0.3f}, 0.5f,0.52f,0.55f);           // north barrier W (gap 308..316 for ramp)
    box({408,6.8f,1444.2f}, {184,1.0f,0.3f}, 0.5f,0.52f,0.55f);           // north barrier E
    for(float px : {120.0f,200.0f,280.0f,320.0f,400.0f,480.0f}){
        box({px,3,1445}, {0.8f,6,0.8f}, 0.5f,0.52f,0.55f);                // deck pillars (clear of lanes)
        box({px,3,1455}, {0.8f,6,0.8f}, 0.5f,0.52f,0.55f);
    }
    box({505,6.15f,1445}, {10,0.3f,22}, 0.55f,0.56f,0.58f);               // east landing (deck -> north ramp strip)
    box({95,6.15f,1445}, {10,0.3f,22}, 0.55f,0.56f,0.58f);                // west landing
    box({505,3,1436}, {0.8f,6,0.8f}, 0.5f,0.52f,0.55f); box({505,3,1454}, {0.8f,6,0.8f}, 0.5f,0.52f,0.55f);
    box({95,3,1436}, {0.8f,6,0.8f}, 0.5f,0.52f,0.55f);  box({95,3,1454}, {0.8f,6,0.8f}, 0.5f,0.52f,0.55f);
    for(int i=0;i<11;i++){ float top=6.3f-(i+1)*0.525f;                    // east ramp (descends east, Z 1434..1442)
        box({510+(i+0.5f)*2.4f, top/2, 1438}, {2.4f,top,8}, 0.52f,0.53f,0.55f); }
    for(int i=0;i<11;i++){ float top=6.3f-(i+1)*0.525f;                    // west ramp (descends west)
        box({90-(i+0.5f)*2.4f, top/2, 1438}, {2.4f,top,8}, 0.52f,0.53f,0.55f); }
    for(int i=0;i<11;i++){ float top=6.3f-(i+1)*0.525f;                    // north interchange ramp (descends north at X=312)
        box({312, top/2, 1444-(i+0.5f)*2.4f}, {8,top,2.4f}, 0.52f,0.53f,0.55f); }
    sign(300,7.6f,1456.2f, 10,1.5f, 7, 3.14159f);                          // transit board on deck south face (generic)
    // ===== Map-completion slice 3: tunnel hill (1200,750) =====
    // New hill astride the X=1200 road, composed from two side masses +
    // roof slab so the channel (X 1194..1206, clear height 5m) stays open
    // for player (1.8m) and vehicles (collision top 1.2m; bus body ~3.6m
    // visual also clears). Upper tiers visual-only, same pattern as hill().
    box({1167,9,750}, {54,18,100}, 0.32f,0.44f,0.28f);                     // west mass
    box({1233,9,750}, {54,18,100}, 0.32f,0.44f,0.28f);                     // east mass
    box({1200,11.5f,750}, {12,13,100}, 0.3f,0.42f,0.27f);                  // roof slab over channel (Y 5..18)
    box({1200,20,750}, {90,4,76}, 0.28f,0.4f,0.25f, false);                // upper tier 1 (visual)
    box({1200,23.5f,750}, {60,3,50}, 0.26f,0.38f,0.24f, false);            // upper tier 2 (visual)
    box({1200,5.75f,700}, {14,1.5f,1.5f}, 0.55f,0.56f,0.58f);              // north portal lintel
    box({1200,5.75f,800}, {14,1.5f,1.5f}, 0.55f,0.56f,0.58f);              // south portal lintel
    sign(1200,7.6f,698.8f, 8,1.5f, 7, 3.14159f);                           // north portal board (generic transit)
    sign(1200,7.6f,801.2f, 8,1.5f, 7, 0.0f);                               // south portal board
    box({1196,0.06f,750}, {3,0.12f,100}, 0.6f,0.6f,0.58f, false);          // tunnel walkway W
    box({1204,0.06f,750}, {3,0.12f,100}, 0.6f,0.6f,0.58f, false);          // tunnel walkway E
    for(float tz=708;tz<=792;tz+=14) box({1200,0.05f,tz}, {0.3f,0.02f,3}, 0.9f,0.9f,0.85f, false); // tunnel centre dashes
    for(float tz : {720.0f,750.0f,780.0f}){                                // tunnel wall lights
        box({1194.3f,4.2f,tz}, {0.3f,0.4f,1.2f}, 1.0f,0.9f,0.6f, false); boxes.back().emissive=0.9f; boxes.back().tex=0;
        box({1205.7f,4.2f,tz}, {0.3f,0.4f,1.2f}, 1.0f,0.9f,0.6f, false); boxes.back().emissive=0.9f; boxes.back().tex=0;
        lamps.push_back({1200,4.5f,tz});
    }
    // ===== Map-completion slice 4: Mid-Levels escalator (Peak south slope) =====
    // Stepped treads (rise 0.45m < STEP_H 1.02, same climb pattern as the
    // footbridge/interior stairs) from ground at Z=1234 (south of the Peak
    // hill base box, whose south face is Z=1168 and would otherwise block
    // the lower flight) rising north to y=27 at Z=1080, where a landing +
    // connector slab meet the existing Peak stairs (tread top 27.85 there,
    // a 0.85m step). Host-tested climb: tools/test_escalator_tunnel.cpp.
    for(int i=0;i<60;i++){ float top=0.45f*(i+1);
        box({140, top-0.15f, 1232.7f-i*2.57f}, {3.2f,0.3f,2.7f}, 0.55f,0.54f,0.52f); } // escalator treads
    box({140,26.85f,1077}, {8,0.3f,8}, 0.55f,0.54f,0.52f);                 // top landing (top y=27)
    box({145.75f,26.85f,1077}, {3.5f,0.3f,6}, 0.55f,0.54f,0.52f);          // connector to Peak stairs
    boxR({138.3f,14.4f,1157}, {0.15f,0.1f,156}, 0.35f,0.37f,0.4f, 0.174f, 0); // handrail W (visual)
    boxR({141.7f,14.4f,1157}, {0.15f,0.1f,156}, 0.35f,0.37f,0.4f, 0.174f, 0); // handrail E (visual)
    for(int i=0;i<60;i+=10){ float top=0.45f*(i+1);                        // handrail posts (visual)
        box({138.3f, top+0.45f, 1232.7f-i*2.57f}, {0.08f,0.9f,0.08f}, 0.35f,0.37f,0.4f, false);
        box({141.7f, top+0.45f, 1232.7f-i*2.57f}, {0.08f,0.9f,0.08f}, 0.35f,0.37f,0.4f, false); }
    box({138.4f,1.5f,1236}, {0.3f,3,0.3f}, 0.5f,0.52f,0.55f);              // entrance posts
    box({141.6f,1.5f,1236}, {0.3f,3,0.3f}, 0.5f,0.52f,0.55f);
    box({140,3.1f,1236}, {3.8f,0.25f,0.4f}, 0.5f,0.52f,0.55f, false);      // entrance lintel
    sign(140,2.2f,1236.3f, 3,0.8f, 7, 0.0f);                               // entrance board (generic transit)
    // ===== Map-completion slice 5: shopping mall (island east) =====
    // 90x60 building() (style 5 storefront by position hash) with door +
    // slice-3 upper floor; ground floor subdivided into 6 shop units
    // around a central atrium (door -> counter axis kept clear). Front
    // plaza joins the Z=1150 road; west plaza joins the X=1200 road.
    box({1285,0.02f,1135}, {120,0.04f,30}, 0.58f,0.58f,0.56f, false);      // south plaza
    box({1220,0.02f,1090}, {40,0.04f,70}, 0.58f,0.58f,0.56f, false);       // west plaza
    building(1285,1090, 90,60, 14, 0.7f,0.66f,0.62f, true, "商場");        // mall (site "mall")
    // shop-unit dividers (gaps at Z 1078..1082 and 1098..1112; front-east
    // gap also serves the slice-3 stair flight along the east wall)
    for(float dx : {1272.0f,1298.0f}){
        box({dx,1.5f,1070}, {0.3f,3,16}, 0.82f,0.78f,0.7f);
        box({dx,1.5f,1090}, {0.3f,3,16}, 0.82f,0.78f,0.7f);
        box({dx,1.5f,1115}, {0.3f,3,6}, 0.82f,0.78f,0.7f);
    }
    box({1256,1.5f,1080}, {32,3,0.3f}, 0.82f,0.78f,0.7f);                  // west cross walls
    box({1256,1.5f,1100}, {32,3,0.3f}, 0.82f,0.78f,0.7f);
    box({1314,1.5f,1080}, {32,3,0.3f}, 0.82f,0.78f,0.7f);                  // east cross walls
    box({1314,1.5f,1100}, {32,3,0.3f}, 0.82f,0.78f,0.7f);
    box({1250,0.55f,1070}, {4,1.1f,0.8f}, 0.35f,0.28f,0.2f);               // shop counters
    box({1250,0.55f,1090}, {4,1.1f,0.8f}, 0.35f,0.28f,0.2f);
    box({1250,0.55f,1110}, {4,1.1f,0.8f}, 0.35f,0.28f,0.2f);
    box({1320,0.55f,1070}, {4,1.1f,0.8f}, 0.35f,0.28f,0.2f);
    box({1320,0.55f,1090}, {4,1.1f,0.8f}, 0.35f,0.28f,0.2f);
    box({1285,0.35f,1090}, {5,0.7f,5}, 0.45f,0.36f,0.26f);                 // atrium planter
    { Round mb; mb.kind=0; mb.pos={1285,1.15f,1090}; mb.scale={1.7f,0.95f,1.7f};
      mb.color[0]=0.18f; mb.color[1]=0.44f; mb.color[2]=0.2f; rounds.push_back(mb); }
    sign(1285,11.0f,1120.3f, 16,2.0f, 19);                                 // 商場 neon (Signs.h id 19)
    sign(1278,2.6f,1105, 4,0.9f, 0);                                       // atrium boards (existing Signs.h ids)
    sign(1292,2.6f,1075, 4,0.9f, 9);
    lamps.push_back({1260,4.5f,1130}); lamps.push_back({1310,4.5f,1130});  // plaza lamps
    box({1260,2.2f,1130}, {0.18f,4.4f,0.18f}, 0.3f,0.3f,0.32f); box({1260,4.5f,1130}, {0.5f,0.25f,0.5f}, 1.0f,0.95f,0.7f, false);
    box({1310,2.2f,1130}, {0.18f,4.4f,0.18f}, 0.3f,0.3f,0.32f); box({1310,4.5f,1130}, {0.5f,0.25f,0.5f}, 1.0f,0.95f,0.7f, false);
    // ===== Map-completion slice 6: university campus (Kowloon east) =====
    // Per 总体规划 (university in Kowloon-east public district), west of
    // the estate across the existing Z=-1000 road. Teaching block centre
    // (620,-1090) = MapSites "university" (style 2 by position hash).
    box({620,0.02f,-1060}, {160,0.04f,90}, 0.56f,0.56f,0.54f, false);      // campus plaza
    building(620,-1090, 40,18, 15, 0.78f,0.7f,0.58f, true, "大學");        // teaching block (door+interior)
    building(560,-1090, 24,14, 10, 0.72f,0.66f,0.6f, true, "圖書館");      // library block
    box({620,0.045f,-1035}, {90,0.05f,36}, 0.28f,0.56f,0.28f, false);      // sports field
    box({620,0.08f,-1035}, {0.4f,0.02f,36}, 0.95f,0.97f,1.0f, false);      // field centre line
    box({612,2,-1012}, {1.2f,4,1.2f}, 0.7f,0.62f,0.5f);                    // gate pillars
    box({628,2,-1012}, {1.2f,4,1.2f}, 0.7f,0.62f,0.5f);
    box({620,4.3f,-1012}, {18,0.6f,1.4f}, 0.65f,0.57f,0.46f, false);       // gate lintel
    sign(620,3.2f,-1011.2f, 8,1.4f, 20);                                   // 大學 neon (Signs.h id 20)
    box({660,4.5f,-1040}, {0.18f,9.0f,0.18f}, 0.7f,0.7f,0.72f);            // flag pole
    box({661.2f,8.4f,-1040}, {2.2f,1.3f,0.06f}, 0.85f,0.15f,0.15f, false); // flag
    boxes.back().emissive=0.35f; boxes.back().tex=0;
    for(float tx : {545.0f,695.0f}) for(float tz : {-1030.0f,-1095.0f}){  // campus trees
        box({tx,2.0f,tz}, {0.3f,4.0f,0.3f}, 0.45f,0.36f,0.26f);
        box({tx,5.0f,tz}, {4.5f,2.0f,4.5f}, 0.25f,0.55f,0.25f, false); }
    box({600,0.3f,-1055}, {4,0.5f,0.8f}, 0.5f,0.42f,0.3f);                 // benches
    box({640,0.3f,-1055}, {4,0.5f,0.8f}, 0.5f,0.42f,0.3f);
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
        if(x>-300&&x<0&&z>-1080&&z<-920) return true;         // NEXT-GEN Bihu lake
        if(x>-580&&x<-320&&z>860&&z<1060) return true;        // NEXT-GEN sports centre
        if(x>790&&x<1120&&z>-1100&&z<-940) return true;       // NEXT-GEN public housing estate
        if(x>1120&&x<1360&&z>-1100&&z<-800) return true;      // Map round: hospital+school district
        if(x>-1460&&x<-920&&z>960&&z<1440) return true;       // Map round: container port SW
        if(x>-520&&x<-300&&z>-1580&&z<-1320) return true;     // Story round: mainland prep shore
        if(x>880&&x<1400&&z>1160&&z<1400) return true;        // Map-completion slice 1: airport SE
        if(x>40&&x<580&&z>1380&&z<1500) return true;          // Map-completion slice 2: interchange deck/ramps
        if(x>1120&&x<1280&&z>680&&z<820) return true;         // Map-completion slice 3: tunnel hill
        if(x>115&&x<170&&z>1055&&z<1265) return true;         // Map-completion slice 4: escalator strip (Peak exclusion covers most)
        if(x>1190&&x<1400&&z>1010&&z<1180) return true;       // Map-completion slice 5: mall + plazas
        if(x>520&&x<720&&z>-1120&&z<-990) return true;        // Map-completion slice 6: university campus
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
        if(std::abs(x-1000)<14||std::abs(x+1000)<14||std::abs(z+1000)<14) continue; // Map round roads
        if(std::abs(x-1100)<14&&z>1100&&z<1300) continue;     // Map-completion slice 1: airport spur
        if(std::abs(z-1450)<14||(std::abs(x-1400)<14&&z>1100)) continue; // Map-completion slice 2: ring + east link
        if(std::abs(x-1200)<14&&z>480&&z<1180) continue;      // Map-completion slice 3: X=1200 road
        if(rnd()<0.22f) continue;                              // gaps / parks
        float w=18+rnd()*22, d=18+rnd()*22;
        float h=14+rnd()*rnd()*85;                             // 14..~99m towers
        float cr=0.55f+rnd()*0.3f, cg=0.52f+rnd()*0.28f, cb=0.5f+rnd()*0.3f;
        box({x,h/2,z}, {w,h,d}, cr,cg,cb);
        boxes.back().emissiveNight=0.35f;       // lit windows feel at night
        if(rnd()<0.3f) box({x,h+1.2f,z}, {w*0.5f,2.4f,d*0.5f}, cr*0.9f,cg*0.9f,cb*0.9f, false); // rooftop block
    }
    // Causeway Bay / North Point denser shore massing (east island)
    // Slice 3: same rnd() call order/count as before, but blocks landing on
    // the new X=1200 road are skipped (road corridor stays clear).
    for(float gx=600;gx<=1250;gx+=48){ float h=25+rnd()*55; float bx=gx+(rnd()-0.5f)*14, bz=600+(rnd()-0.5f)*30;
        float bw=20+rnd()*14, bd=20+rnd()*14; float cr=0.6f+rnd()*0.25f, cg=0.58f+rnd()*0.22f, cb=0.55f+rnd()*0.25f;
        if(std::abs(bx-1200)<24) continue;
        box({bx,h/2,bz}, {bw,h,bd}, cr,cg,cb); boxes.back().emissiveNight=0.35f; }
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
    shop(230,648,"gun","槍店·中環"); // Map round: island gun shop zone (door front)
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
    addCar(532,628,0.5f,"police","警车",0.9f,0.9f,0.95f,48,true); // Map round: Wan Chai police parked car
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
    // HK slice 2: green NT taxis (estate row, z=-1000 line) + blue Lantau taxis
    // (SSP west corridor on the z=-850 road). Same taxi geometry, zone colours
    // from LaneRule; traffic lane-keeping pulls them onto the left lane.
    { float r,g,b; taxiColorForZone(1,r,g,b);
      addCar(860,-1002.2f,1.5708f,"taxi","绿的·新界",r,g,b,46,false,true);
      addCar(1020,-997.8f,-1.5708f,"taxi","绿的·新界",r,g,b,46,false,true); }
    { float r,g,b; taxiColorForZone(2,r,g,b);
      addCar(-640,-852.2f,1.5708f,"taxi","蓝的·大屿山",r,g,b,46,false,true);
      addCar(-520,-847.8f,-1.5708f,"taxi","蓝的·大屿山",r,g,b,46,false,true); }
    // HK slice 2: minibuses on the Nathan Rd route (dwell at stops, see update).
    addCar(2.2f,-620,0,"minibus","小巴",0.92f,0.88f,0.78f,40,false,true);
    addCar(-2.2f,-740,3.14159f,"minibus","小巴",0.92f,0.88f,0.78f,40,false,true);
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
    // Map round: gun-shop keeper stand points (behind the counter; positions
    // from MapSites gunShopKeeperPos). Generic Ped NPCs — purchase logic is
    // next round; keepers wander with the normal Ped AI after spawn.
    { Ped k1; k1.pos={0,0,-864.2f}; k1.tx=k1.pos.x; k1.tz=k1.pos.z; k1.hostile=false; k1.hp=100;
      k1.color[0]=0.25f; k1.color[1]=0.25f; k1.color[2]=0.3f; peds.push_back(k1); }
    { Ped k2; k2.pos={230,0,635.8f}; k2.tx=k2.pos.x; k2.tz=k2.pos.z; k2.hostile=false; k2.hp=100;
      k2.color[0]=0.25f; k2.color[1]=0.25f; k2.color[2]=0.3f; peds.push_back(k2); }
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
    addLoot(540,640,"彈藥盒",900,1,1,1,1,"🔫");   // Map round: Wan Chai police
    addLoot(1240,-1020,"醫療包",1200,1,1,1,1,"🩹"); // Map round: hospital
    addLoot(-1150,1220,"軍用物資",6000,3,2,2,2,"📦"); // Map round: port warehouse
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
        // HK slice 2: minibus stops on Nathan Rd (green pole + Signs.h transit
        // board, id 7; smaller than bus shelters). Minibus traffic dwells here.
        auto minibusStop=[&](float x,float z,float rotY){
            box({x,1.4f,z},{0.09f,2.8f,0.09f},0.15f,0.5f,0.25f,false); // green pole
            box({x,2.95f,z},{0.5f,0.18f,0.5f},0.15f,0.5f,0.25f,false); // green cap
            sign(x,2.45f,z,0.9f,0.55f,7,rotY);
        };
        minibusStop(8.6f,-600,1.5708f); minibusStop(-8.6f,-700,1.5708f); minibusStop(8.6f,-800,1.5708f);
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
    // HK slice 4: shop shutters slide toward their hours target (~1.2s travel).
    for (auto& sh : shutters) {
        float tgt = shopShutterTarget(shopIsOpen(sh.kind, shopDayTime));
        float step = dt / 1.2f;
        sh.open01 += clampf(tgt - sh.open01, -step, step);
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
        // HK slice 4: rush-hour congestion (peak slows traffic, night frees it).
        // Chunk tiers above still freeze far traffic; no extra traversal added.
        if (trafficDensity > 1.2f) v.speed *= 0.85f;
        else if (trafficDensity < 0.6f) v.speed *= 1.05f;
        // 0.9.4 timetable feel: trams dwell 3s at stops, ferry dwells 4s at piers
        if (v.dwellT > 0) { v.dwellT -= vdt; v.speed = 0; }
        else if (v.type=="tram") {
            static const float stops[4] = {-360,-120,120,360};
            for (int si=0;si<4;si++) if (std::abs(v.pos.x-stops[si])<3.0f && v.lastStop!=si) { v.dwellT=3.0f; v.lastStop=si; v.speed=0; break; }
            if (std::abs(v.pos.x)>500) v.lastStop=-1;
        } else if (v.type=="ferry") {
            if (std::abs(std::abs(v.pos.z)-460.0f)<4.0f && v.lastStop!= (v.pos.z>0?1:0)) { v.dwellT=4.0f; v.lastStop=(v.pos.z>0?1:0); v.speed=0; }
        } else if (v.type=="minibus") {
            // HK slice 2: Nathan Rd minibus route, dwell 2.5s at each stop.
            static const float mstops[3] = {-600,-700,-800};
            for (int si=0;si<3;si++) if (std::abs(v.pos.z-mstops[si])<3.0f && v.lastStop!=si) { v.dwellT=2.5f; v.lastStop=si; v.speed=0; break; }
            if (std::abs(v.pos.z+700.0f)>220.0f) v.lastStop=-1;
        }
        v.pos.x += std::sin(v.yaw)*v.speed*vdt;
        v.pos.z += std::cos(v.yaw)*v.speed*vdt;
        // HK slice 2: left-hand lane keeping (LaneRule). Scripted traffic is
        // pulled laterally onto its legal lane at a gentle rate; the boundary
        // U-turn (yaw+=pi below) flips the target lane automatically. Trams
        // stay on rails and the ferry on water (exempt). Road centre lines:
        // Nathan/bridge x=0, island shore z=545, Mong Kok z=-850, NT z=-1000.
        if (v.speed > 0 && v.type != "tram" && v.type != "ferry") {
            float cx = v.pos.x, cz = v.pos.z; bool onRoad = true;
            if (std::abs(v.pos.x) < 25.0f) { cx = 0.0f; }
            else if (std::abs(v.pos.z - 545.0f) < 25.0f) { cz = 545.0f; }
            else if (std::abs(v.pos.z + 850.0f) < 25.0f) { cz = -850.0f; }
            else if (std::abs(v.pos.z + 1000.0f) < 25.0f) { cz = -1000.0f; }
            else onRoad = false;
            if (onRoad) {
                float corr = laneCorrection(v.pos.x, v.pos.z, cx, cz, v.yaw);
                float step = clampf(corr, -1.6f * vdt, 1.6f * vdt);
                Vec3 lv = laneLeftVec(v.yaw);
                v.pos.x += lv.x * step; v.pos.z += lv.z * step;
            }
        }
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
