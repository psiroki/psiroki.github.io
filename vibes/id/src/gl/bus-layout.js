// Where everything is on the paper cutout, in pixels of assets-src/ikarus.png.
// Used by both the mesh (bus-mesh.js) and the texture converter
// (tools/make-texture.mjs).
//
// Positions on the bus are given as (x, h): x is the image x, which runs towards
// the front of the bus on the sides and the roof, and h is the height above the
// bottom edge of the body.

export const TEXTURE_SIZE = [2154, 1616];

/** The roof strip is 320 px wide and the real bus is 2.5 m wide. */
export const METERS_PER_PIXEL = 2.5 / 320;

export const BODY = {
  back: 407,
  front: 1770,
  roof: 350,
  // Top edge from back to front: rear window slant, roof, brow, windscreen.
  top: [[407, 197], [415, 350], [1722, 350], [1748, 342], [1770, 173]],
  // Bottom edge from back to front: it tapers up at both ends.
  bottom: [[407, 21], [473, 0], [1712, 0], [1770, 11]],
};

/** The left side is upside down on the sheet, the right side is upright. */
export const SIDE_Y = {
  left: (h) => 185 + h,
  right: (h) => 1208 - h * (352 / 350),
};

// Rectangles as seen from outside. x runs from the bus's left to its right,
// y from the top of the part to its bottom.
export const ROOF = { x: [433, 1721], left: 537, right: 854 };
export const BROW = { left: 2086, right: 1773, top: 840, bottom: 861 };
export const WINDSCREEN = { left: 2088, right: 1772, top: 866, bottom: 1033 };
export const NOSE = { left: 2090, right: 1770, top: 1033, bottom: 1195 };
export const REAR_WINDOW = { left: 402, right: 92, top: 530, bottom: 382 };
export const TAIL = { left: 403, right: 88, top: 382, bottom: 208 };

export const WHEEL = {
  radius: 66,
  // The painted tyres aren't quite round, so sample a little inside them.
  textureRadius: 62,
  hubHeight: 34.5,
  rear: 751.5,
  front: 1448,
  // Centres of the painted wheels.
  art: {
    left: { rear: [753, 219], front: [1448, 219] },
    right: { rear: [750, 1173], front: [1448, 1173] },
  },
};

/** Opening cut in the body around each wheel: a rounded box shape. */
export const ARCH = { halfWidth: 71, height: 110, roundness: 3.5 };
