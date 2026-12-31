## Facial animation

For custom FBXs with shape keys named Face_blink_l, Face_blink_r, Face_smile, Face_brows and Face_press, use the bundled auto-rig to create matching control bones. Use the pose panel or call MCP `face_key(expression="blink", frame=12)` and `face_key(expression="smile", frame=48, strength=0.45)`. Stride maps 0–90 degrees of local X rotation to 0–100% of each shape. The shoulder correction runs in the viewport and review render. Animation-only FBX does not bake these mesh corrections or shape changes.

## Clothing and portrait rendering

The viewport and review renderer simulate fitted garments on StrideRig characters. Use separate skinned meshes with suit, shirt, pants, cloth, jacket, trouser or jeans in their names. The solver uses damped inertia, gravity, edge constraints, contact with nearby skin samples and tapered capsules on the spine and limbs. Play sequentially at 30 fps for repeatable results. Seeking resets inertia. This is a fitted garment approximation. The Cloth tab stores one preset and clearance per actor. Contact between separate garments uses bind-pose vertex-to-triangle matches in both directions. The solver pushes higher ranks outward. Shirt, pants and suit are rank 1, Vest, Hoodie and Sweater are rank 2, Jacket, Coat and Scarf are rank 3. For unrigged T-pose imports, Auto Rig splits merged outfits by named garment materials (e.g. Shirt and Vest), including welded material borders. On a clothing object such as Clothing, Shirt or Outfit, it also checks overlapping disconnected upper panels using surface distance and direction, and distinguishes long trouser islands. A welded single-material surface has no reliable separation boundary and stays intact. Inspect the resulting meshes in Cloth. Existing rigged files require separate objects. MCP auto_rig reports garment_splits and accepts split_clothing=False to opt out. Blender CLI accepts --keep-merged after --. The original source file is untouched. There is no same-rank collision, cloth self-collision or FBX cloth bake.

MCP tool `garment_settings()` reports the selected character's mesh ranks and configuration. Pass `preset="light"`, `gap_cm=0.65`, `layers=True` to change them. Presets include off, light, standard and stiff. Clearance ranges from 0.1 to 1.5 cm. Open an older project to use the standard preset with 0.48 cm clearance.

Name the textured skin object Body or Skin, and the textured eye mesh Eyes or high-poly. The shader approximates soft skin lighting and view-dependent corneal highlights. All object names above are case insensitive.

Run `python check_cloth.py path/to/animation.stride` with the compiled editor to audit a single character. It counts garment vertices deeper than 0.01 display cm inside collision capsules before and after the solver. This measures proxy contacts, not intersection with full body triangles. Check the rendered images as well.

## Fixed camera review

Use `Stride.exe --review examples/Wave.stride 15 235 105` from a binary pipe to capture raw 1280 × 720 RGBA frames at 30 fps. The last three arguments set the yaw in degrees, orthographic height and target height in display units. Use 0 for a front view and 90 for profile. The normal preview keeps its moving camera.

The auto-rig FBX exporter embeds texture files. Separate eye and brow pieces inside the head region follow the skull. The preview discards transparent texture fragments before depth writes.


