# DS3-W2S

Camera chain (RVA from `DarkSoulsIII.exe`):

```
exe + 0x477DBE0        LockTgtMan
  -> [0x2828]          camera params holder
       [0x10..0x40]    CamWorld (4x4, camera-to-world)
       [0x50]          FOV (radians)
       [0x54]          aspect
       [0x58]          near
       [0x5C]          far
```

`View` is the full 4x4 inverse of `CamWorld` (not transpose). The projection matrix is built locally from FOV/aspect/near/far:

```
[ cot(fov/2)/aspect, 0,               0, 0 ]
[ 0,                 cot(fov/2),      0, 0 ]
[ 0,                 0,               1, 1 ]
[ 0,                 0, -near*far/(far-near), 0 ]
```

In DS3 `clip.w = +z` (not `-z`), so points with `clip.w <= 0` are behind the camera and rejected.

```
clip = (x, y, z, 1) * View * P
sx = (clip.x / clip.w * 0.5 + 0.5) * width
sy = (0.5 - clip.y / clip.w * 0.5) * height
```

Relevant IDA functions:

- `sub_14004BA40` — builds the perspective matrix `P` from FOV, aspect, near and far. This is where the DS3-specific row with `w = z` comes from.
- `sub_1406C6170` — reads the camera params holder (`CamWorld`, FOV, aspect, near, far) and prepares the view matrix before calling the projection routine.
- `sub_1406C73B0` — takes a world point, multiplies it by `View * P`, rejects `clip.w <= 0`, and converts the remaining coordinates to screen pixels.

![lol](GASDASD.png)
