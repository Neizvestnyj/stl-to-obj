# External test models

The test fixtures keep their original bytes so their SHA-256 values can be verified.

| File | Source and terms | Geometry | SHA-256 |
|---|---|---|---|
| `multiple_solids.stl` | [Ghostkeeper, SlicerTestModels](https://raw.githubusercontent.com/Ghostkeeper/SlicerTestModels/15f35ffbbd6a40d82d3a176786e636e2ab533c33/stl/multiple_solids.stl), [CC0 1.0](https://github.com/Ghostkeeper/SlicerTestModels/blob/15f35ffbbd6a40d82d3a176786e636e2ab533c33/LICENSE.md) | 8 triangles in two ASCII solids | `ffef73ff1be8a0d51e903c54e8ec13e6d6b7391adbf13659cbf3c89ca016f637` |
| `spot_low_resolution.obj` | [Spot by Keenan Crane, remeshed by Oded Stein](https://github.com/odedstein/meshes/tree/e05bf12d2bee57a1b81a972f49140822726626ec/objects/spot), [pinned public-domain OBJ](https://raw.githubusercontent.com/odedstein/meshes/e05bf12d2bee57a1b81a972f49140822726626ec/objects/spot/spot_low_resolution.obj) | 829 vertices, 1,654 triangles | `87e930ef794271d6c6ab18ded4f8b8343d414720fe655489336c09cc9e7d5430` |

The following larger originals can be downloaded for an optional integration run.

- [Asteroid 101955 Bennu, NASA 3D Resources](https://raw.githubusercontent.com/nasa/NASA-3D-Resources/3fe091d9a3bc68b274266723d81477fc2e70023b/3D%20Printing/Asteroid%20101955%20Bennu/Asteroid%20101955%20Bennu.stl) is a 2,457,684-byte binary STL with 49,152 triangles. SHA-256 `b73419a201cc41cf855197c4b1ffd263b961fa2535b0bf138705c6ec22acc187`. [NASA media guidelines](https://www.nasa.gov/nasa-brand-center/images-and-media/)
- [George Washington by Jean-Antoine Houdon, NPG.78.1](https://3d.si.edu/object/3d/ff28cb3a-ad00-43b3-a928-fa61ab0a288f) is a CC0 scan from the Smithsonian National Portrait Gallery. Extract `NPG_78_1-GeorgeWashington-150k.obj` from the OBJ ZIP. The OBJ has 150,000 triangles and SHA-256 `0738810834680a80f2ec9f243094b075f36f5caddad2a75672fe784c7efdd1a9`. [OBJ ZIP](https://3d-api.si.edu/content/document/3d_package:ff28cb3a-ad00-43b3-a928-fa61ab0a288f/resources/NPG_78_1-GeorgeWashington-150k-4096-obj_std.zip)

Save these files as `bennu.stl` and `washington.obj` in the same directory.
Set `STL2OBJ_MESH_CORPUS` to that directory, then run
`uv run --locked pytest tests/python/test_mesh_fixtures.py`.
