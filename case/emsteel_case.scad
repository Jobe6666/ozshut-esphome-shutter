// =====================================================================
//  Emsteel / OZSHUT shutter controller — 3D-printable enclosure
//  ESP32 DevKit + CC1101 module, wired with Dupont / breadboard jumpers.
//
//  Two parts: a base tray and a friction-fit lid.
//  Everything is parametric — measure your own boards and edit the
//  numbers in the sections below, then re-render.
//
//  Render in OpenSCAD:  set `part` to "base", "lid", or "both" (preview).
// =====================================================================

$fn = 48;

/* [What to render] */
part = "both";        // [base, lid, both]

/* [ESP32 board] */
esp_len      = 55;    // PCB length  (measure yours; 38-pin DevKit ~55)
esp_wid      = 28;    // PCB width   (~28 wide board, ~26 narrow)
esp_th       = 1.6;   // PCB thickness
esp_standoff = 6;     // clearance UNDER the board (pins/solder tails)

/* [CC1101 module] */
cc_shelf = true;      // give the CC1101 its own little mount
cc_len   = 24;        // CC1101 PCB length (E07-M1101D ~24)
cc_wid   = 18;        // CC1101 PCB width  (~18)

/* [Interior room for wiring] */
side_gap      = 8;    // gap on each long side of the ESP32
end_gap       = 10;   // gap at the far (non-USB) end
usb_end_gap   = 14;   // room at the USB end for the plug + cable bend
mid_gap       = 6;    // gap between ESP32 and CC1101 lanes
wire_headroom = 28;   // AIR above the boards for the jumper rat's-nest

/* [Shell] */
wall     = 2.4;       // wall thickness
floor_t  = 2.0;       // floor thickness
corner_r = 3;         // external corner radius

/* [USB opening] (short end wall, centred on the ESP32) */
usb_w = 14;           // width of the USB cutout
usb_h = 9;            // height of the USB cutout

/* [Antenna opening] (long wall, next to the CC1101) */
antenna_d = 6.5;      // SMA bulkhead hole dia; set 0 to omit (bare wire)

/* [Lid] */
lid_t     = 2.0;      // lid top thickness
lip_h     = 6;        // how far the lid plugs into the base
lip_wall  = 1.6;      // lid lip wall thickness
lip_clear = 0.35;     // fit gap — INCREASE if the lid is too tight
vents     = true;     // ventilation slots in the lid

// ---------------------------------------------------------------------
//  Derived dimensions  (no need to edit below)
// ---------------------------------------------------------------------
cc_lane  = cc_shelf ? (mid_gap + cc_wid) : 0;
inner_l  = usb_end_gap + esp_len + end_gap;
inner_w  = side_gap + esp_wid + cc_lane + side_gap;
inner_h  = esp_standoff + esp_th + wire_headroom;
ext_l    = inner_l + 2*wall;
ext_w    = inner_w + 2*wall;
base_h   = floor_t + inner_h;
inner_r  = max(corner_r - wall, 0.6);

esp_x0 = wall + usb_end_gap;
esp_y0 = wall + side_gap;
cc_x0  = wall + (inner_l - cc_len)/2;
cc_y0  = wall + side_gap + esp_wid + mid_gap;

echo(str("EXTERNAL SIZE  L=", ext_l, "  W=", ext_w,
         "  H(base)=", base_h, "  +lid=", base_h + lid_t, " mm"));

// ---------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------
module rrect(l, w, r) {
    hull() {
        translate([r,   r  ]) circle(r);
        translate([l-r, r  ]) circle(r);
        translate([l-r, w-r]) circle(r);
        translate([r,   w-r]) circle(r);
    }
}

// Rest posts + corner guides that cradle a PCB.
module board_mount(x0, y0, l, w, sh) {
    // rest posts
    for (ix=[0,1], iy=[0,1])
        translate([x0 + (ix ? l-4 : 4), y0 + (iy ? w-4 : 4), floor_t])
            cylinder(h=sh, d=5);
    // corner guides (hug the PCB corners, rise just above board top)
    gh = sh + esp_th + 2;
    g  = 3;        // guide post footprint
    for (ix=[0,1], iy=[0,1]) {
        cxp = ix ? x0+l : x0;
        cyp = iy ? y0+w : y0;
        ox  = ix ? 1 : -1;
        oy  = iy ? 1 : -1;
        tx  = (ox > 0) ? cxp + 0.3 : cxp - 0.3 - g;
        ty  = (oy > 0) ? cyp + 0.3 : cyp - 0.3 - g;
        translate([tx, ty, floor_t]) cube([g, g, gh]);
    }
}

// ---------------------------------------------------------------------
//  Base tray
// ---------------------------------------------------------------------
module base() {
    difference() {
        // solid outer shell
        linear_extrude(base_h) rrect(ext_l, ext_w, corner_r);

        // hollow cavity (open top)
        translate([wall, wall, floor_t])
            linear_extrude(base_h + 1) rrect(inner_l, inner_w, inner_r);

        // USB cutout in the x=0 end wall, centred on the ESP32
        translate([-1,
                   esp_y0 + esp_wid/2 - usb_w/2,
                   floor_t + esp_standoff - 1])
            cube([wall + 2, usb_w, usb_h]);

        // antenna hole in the far long wall, next to the CC1101
        if (antenna_d > 0)
            translate([cc_x0 + cc_len/2, ext_w - wall - 1,
                       floor_t + inner_h/2])
                rotate([-90, 0, 0]) cylinder(h = wall + 2, d = antenna_d);
    }

    // board mounts
    board_mount(esp_x0, esp_y0, esp_len, esp_wid, esp_standoff);
    if (cc_shelf) board_mount(cc_x0, cc_y0, cc_len, cc_wid, 4);
}

// ---------------------------------------------------------------------
//  Lid (modelled upright, as it prints: flat top on the bed)
// ---------------------------------------------------------------------
module lid() {
    difference() {
        union() {
            // top plate
            linear_extrude(lid_t) rrect(ext_l, ext_w, corner_r);
            // plug lip that drops into the base cavity
            translate([wall + lip_clear/2, wall + lip_clear/2, lid_t])
                linear_extrude(lip_h)
                    difference() {
                        rrect(inner_l - lip_clear, inner_w - lip_clear, inner_r);
                        offset(-lip_wall)
                            rrect(inner_l - lip_clear, inner_w - lip_clear, inner_r);
                    }
        }
        // ventilation slots
        if (vents)
            for (i = [-2 : 2])
                translate([ext_l/2 + i*6 - 1.25, ext_w*0.2, -1])
                    cube([2.5, ext_w*0.6, lid_t + 2]);
    }
}

// ---------------------------------------------------------------------
//  Output
// ---------------------------------------------------------------------
if (part == "base")      base();
else if (part == "lid")  lid();
else { base(); translate([ext_l + 15, 0, 0]) lid(); }
