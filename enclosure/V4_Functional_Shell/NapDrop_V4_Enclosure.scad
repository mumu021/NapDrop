// ============================================================================
// NapDrop V4 (board-ch32 + 64x35x6.8mm NCM Li-ion) Parametric 3D Enclosure
// Units: millimeters (mm) | Ready for 3D Printing (JLCPCB 9600 Resin / PA12)
// ============================================================================
$fn = 64;

// --- Select part to render: "bottom", "top", "keycap", or "assembly" ---
PART = "assembly";

// --- Outer Pebble Envelope ---
PEBBLE_L    = 108.0;
PEBBLE_W    = 46.0;
PEBBLE_H    = 21.6;
PEBBLE_R_XY = 13.0;
PEBBLE_R_Z  = 7.5;
WALL        = 1.8;

// --- Battery (64x35x6.8 mm + clearance) ---
BAT_X0 = -43.0; BAT_X1 = 22.0;
BAT_Y0 = -18.0; BAT_Y1 = 18.0;

// --- PCB board-ch32 (25.4x18.0x1.6 mm) ---
PCB_X0 = 24.5; PCB_X1 = 49.9;
PCB_Y0 = -5.5; PCB_Y1 = 12.5;
PCB_Z0 = -3.0; PCB_Z1 = -1.4;

// --- Interfaces (aligned to board-ch32 Gerber coords) ---
USBC_Y = 1.60; USBC_Z = 0.23;
LED_X  = 40.65;  LED_Y  = 10.95;
SW1_X  = 33.65;  SW1_Y  = -3.20;
LRA_X  = 37.00;  LRA_Y  = -11.50; LRA_R = 4.20;

module pebble_solid(shrink=0) {
    L = PEBBLE_L - 2*shrink;
    W = PEBBLE_W - 2*shrink;
    H = PEBBLE_H - 2*shrink;
    rxy = max(PEBBLE_R_XY - shrink, 1.0);
    rz  = max(PEBBLE_R_Z  - shrink, 1.0);
    minkowski() {
        linear_extrude(height = max(H - 2*rz, 0.2), center = true)
            offset(r = rxy - rz)
                square([L - 2*rxy, W - 2*rxy], center = true);
        sphere(r = rz);
    }
}

module usbc_cutout() {
    translate([46.5, USBC_Y, USBC_Z])
        rotate([0, 90, 0])
            linear_extrude(height = 10)
                hull() {
                    translate([0, -2.9, 0]) circle(r = 2.2);
                    translate([0,  2.9, 0]) circle(r = 2.2);
                }
}

module bottom_shell() {
    difference() {
        union() {
            // Main bottom half-shell
            difference() {
                intersection() {
                    pebble_solid(0);
                    translate([-60, -30, -20]) cube([120, 60, 20]);
                }
                pebble_solid(WALL);
                // Perimeter female snap-fit rabbet step
                intersection() {
                    pebble_solid(0.95);
                    translate([-60, -30, -1.1]) cube([120, 60, 2.0]);
                }
            }
            // Internal structural features clipped to outer pebble
            intersection() {
                pebble_solid(0.2);
                union() {
                    // Battery/PCB dividing rib with wire notch
                    difference() {
                        translate([22.2, -19.5, -9.5]) cube([1.8, 39.0, 9.0]);
                        translate([21.5, -9.0, -2.2]) cube([3.2, 20.0, 3.0]);
                    }
                    // 4 PCB corner support seats (Z = PCB_Z0)
                    translate([24.6, -5.4, -9.5]) cube([3.0, 2.4, 9.5 + PCB_Z0]);
                    translate([24.6, 10.0, -9.5]) cube([3.0, 2.4, 9.5 + PCB_Z0]);
                    translate([46.5, -5.4, -9.5]) cube([3.0, 2.4, 9.5 + PCB_Z0]);
                    translate([43.0, 10.0, -9.5]) cube([2.8, 2.4, 9.5 + PCB_Z0]);
                    // 0832 LRA palm-coupled circular cradle
                    difference() {
                        translate([LRA_X, LRA_Y, -9.5]) cylinder(h = 4.3, r = LRA_R + 1.2);
                        translate([LRA_X, LRA_Y, -8.8]) cylinder(h = 4.5, r = LRA_R);
                        translate([LRA_X-2.0, LRA_Y, -8.3]) cube([4.0, 7.0, 4.0]);
                    }
                    // Battery side locating ribs
                    translate([-30, 18.2, -9.5]) cube([45, 2.3, 7.5]);
                    translate([-30, -20.5, -9.5]) cube([45, 2.3, 7.5]);
                    // SW1 local guide boss
                    translate([SW1_X, SW1_Y, -10.8]) cylinder(h = 5.0, r = 4.4);
                }
            }
        }
        usbc_cutout();
        // SW1 through-bore + anti-dropout counterbore
        translate([SW1_X, SW1_Y, -12.0]) cylinder(h = 7.0, r = 2.2);
        translate([SW1_X, SW1_Y, -8.2])  cylinder(h = 3.7, r = 3.2);
    }
}

module top_shell() {
    difference() {
        union() {
            // Main top half-shell
            difference() {
                intersection() {
                    pebble_solid(0);
                    translate([-60, -30, 0]) cube([120, 60, 20]);
                }
                pebble_solid(WALL);
            }
            // Male snap-fit tongue lip
            difference() {
                intersection() {
                    pebble_solid(1.15);
                    translate([-60, -30, -0.95]) cube([120, 60, 1.25]);
                }
                pebble_solid(1.95);
            }
            // 2 PCB gentle hold-down pins
            intersection() {
                pebble_solid(0.2);
                union() {
                    translate([26.2, -4.1, PCB_Z1 + 0.1]) cylinder(h = 11.0, r = 1.2);
                    translate([44.4, 11.1, PCB_Z1 + 0.1]) cylinder(h = 11.0, r = 1.2);
                }
            }
        }
        usbc_cutout();
        // RGB LED (D1) thinning dimple (leaves 0.65 mm translucent window)
        intersection() {
            pebble_solid(0.65);
            translate([LED_X, LED_Y, 2.0]) cylinder(h = 9.0, r = 1.4);
        }
    }
}

module keycap() {
    cylinder(h = 2.2, r = 1.2);
    translate([0, 0, 1.8]) cylinder(h = 1.1, r = 2.9);
    translate([0, 0, 2.5]) cylinder(h = 4.0, r = 1.95);
}

if (PART == "bottom") bottom_shell();
else if (PART == "top") top_shell();
else if (PART == "keycap") keycap();
else {
    color("SteelBlue") bottom_shell();
    translate([0, 0, 12]) color("SkyBlue", 0.7) top_shell();
    translate([SW1_X, SW1_Y, -14]) color("Gold") keycap();
}
