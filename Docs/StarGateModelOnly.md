# Neon Star Gate — model only (v0.5)

UE 5.7. Extracted from Boost Transit review v0.5, commit `83953c4`.
This change contains only the gate mesh and its appearance. No gameplay, ship,
Expressway, tunnel, camera, Niagara, Blueprint or C++ changes are included.

## Use

After checking out this branch and downloading Git LFS assets, drag
`/Game/FX/Fx_Boost/Neon3D/SM_NeonStarGate` into a level as a Static Mesh Actor.
Keep the existing Content paths when copying these assets into another project.
No custom plugin or C++ class is required to display the model.
Triggers, teleportation and acceleration are intentionally not included.

## Included assets

- `SM_NeonStarGate`: hollow rounded five-point star, front/rear rails.
- `M_NeonGate3D`: procedural gate material; no external game textures.
- `MI_NeonGateFrame`: slot 0 / FrameGlass.
- `MI_NeonGateEnergy`: slot 1 / Energy.
- `MI_NeonGateAccent`: slot 2 / Accent.

The complete five-package dependency closure was loaded and checked in UE 5.7.
There are no missing game dependencies and no dependency on the full v0.5 update.
See `Docs/StarGateModelDependencies.json` for the machine-readable result.

## Editable mesh source

`Extras/BoostTransit/SourceArt/SM_NeonStarGate.obj` and its `.mtl` are editable
DCC source files. The MTL preserves material-slot names; it does not reproduce
the Unreal procedural neon shader. Reassign or recreate the shader outside UE.
For UE reimport on another machine, set the mesh's import source to your local OBJ.

- Units: centimetres. Front: +Y. Up: +Z.
- Clear opening radius: 382.4105 cm; depth: 90 cm.
- Source geometry: 14,400 vertices / 28,800 triangles.
- Materials and glow can be adjusted in the three material instances.
- Glow appearance depends on bloom and exposure in the receiving scene.

## 中文说明

此包只含 v0.5 的星形 Gate 模型、显示所需材质和 OBJ 源文件。
拖入 SM_NeonStarGate 即可显示；不包含穿门加速、传送、碰撞触发或隧道逻辑。
复制资源时保持 Content 内路径不变。模型可在 UE 5.7 使用，OBJ 可导入建模软件。
