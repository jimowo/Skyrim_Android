"""Apply the RG DS 640x480 minimum preset to an existing local save directory."""
from configparser import RawConfigParser
from pathlib import Path
from shutil import copyfile
import sys

settings = {
    "Skyrim.INI": {
        "Display": dict(iShadowMapResolutionPrimary=128, fShadowLODMaxStartFade=0,
                        fSpecularLODMaxStartFade=0, fLightLODMaxStartFade=0,
                        bShadowsOnGrass=0, bDrawLandShadows=0, bDrawShadows=0,
                        bActorSelfShadowing=0, bEquippedTorchesCastShadows=0,
                        bDoSpecularPass=0, bUseSunbeams=0, bSimpleLighting=0,
                        bUseRefractionShader=0, bDynamicWindowReflections=0,
                        bMainZPrepass=0, bShadowMaskZPrepass=0, bMTRendering=0,
                        bAllowPartialPrecision=1, bDoTallGrassEffect=0,
                        bUseFakeFullScreenMotionBlur=0, bTransparencyMultisampling=0,
                        fMeshLODLevel1FadeTreeDistance=512, fMeshLODLevel2FadeTreeDistance=256),
        "Grass": dict(bAllowCreateGrass=0, bAllowLoadGrass=0, bDrawShaderGrass=0),
        "Trees": dict(bEnableTreeAnimations=0, bForceFullDetail=0),
        "Imagespace": dict(bDoDepthOfField=0, bDoRadialBlur=0),
        "LOD": dict(fLODMultTrees=0.5),
        "TerrainManager": dict(bDisplayCloudLOD=0),
        "Water": dict(bReflectLODObjects=0, bReflectLODLand=0, bReflectLODTrees=0,
                      bReflectSky=0, bUseWaterDepth=0, bUseWaterReflections=0,
                      bUseWaterHiRes=0, bForceLowDetailWater=1, bUseWaterReflectionBlur=0,
                      bUseCubeMapReflections=0, bUseWaterShader=0,
                      bUseWaterRefractions=0, bUseWaterDisplacements=0),
    },
    "SkyrimPrefs.ini": {
        "Display": {
            "iSize W": 640, "iSize H": 480, "bFull Screen": 1, "iPresentInterval": 1,
            **dict(iMultiSample=0, iWaterMultisamples=0, iMaxAnisotropy=0,
                   iTexMipMapSkip=2, iTexMipMapMinimum=4, bFXAAEnabled=0,
                   iShadowMapResolution=128, iShadowMapResolutionSecondary=128,
                   iShadowMapResolutionPrimary=128, iShadowFilter=0, iShadowMaskQuarter=4,
                   bTreesReceiveShadows=0, bDrawLandShadows=0, bDeferredShadows=0,
                   bShadowsOnGrass=0, fShadowDistance=0, fInteriorShadowDistance=0,
                   iActorShadowCountInt=0, iActorShadowCountExt=0, iBlurDeferredShadowMask=0,
                   fSpecularLODStartFade=0, fLightLODStartFade=0,
                   fMeshLODLevel1FadeDist=512, fMeshLODLevel2FadeDist=256,
                   fTreesMidLODSwitchDist=512, fDecalLOD1=0, fDecalLOD2=0,
                   iMaxDecalsPerFrame=0, iMaxSkinDecalsPerFrame=0, bFloatPointRenderTarget=0),
        },
        "Grass": dict(fGrassStartFadeDistance=0, b30GrassVS=0),
        "LOD": dict(fLODFadeOutMultActors=2, fLODFadeOutMultObjects=0.8, fLODFadeOutMultItems=0.5),
        "TerrainManager": dict(fTreeLoadDistance=2048, fBlockMaximumDistance=8192,
                               fBlockLevel1Distance=4096, fBlockLevel0Distance=2048,
                               fSplitDistanceMult=0.1),
        "Trees": dict(bRenderSkinnedTrees=0, uiMaxSkinnedTreesToRender=0),
        "Imagespace": dict(iRadialBlurLevel=0, bDoDepthOfField=0),
        "BlurShaderHDR": dict(bDoHighDynamicRange=0),
        "Water": dict(bReflectLODLand=0, bReflectLODObjects=0, bReflectLODTrees=0,
                      bReflectSky=0, bUseWaterDepth=0, bUseWaterReflections=0,
                      bUseWaterRefractions=0, bUseWaterDisplacements=0),
        "Decals": dict(bDecals=0, bSkinnedDecals=0, uMaxDecals=0, uMaxSkinDecals=0,
                       uMaxSkinDecalsPerActor=0),
    }
}


def apply(root, near=False, tight=False):
    files = []
    for name, groups in settings.items():
        path = root / "Documents" / "My Games" / "Skyrim" / name
        cfg = RawConfigParser(strict=False)
        cfg.optionxform = str
        with path.open(encoding="latin1") as f:
            cfg.read_file(f)
        if name == "SkyrimPrefs.ini" and cfg.has_section("Decals"):
            for key in ("iSize W", "iSize H", "bFull Screen", "iPresentInterval"):
                cfg.remove_option("Decals", key)
        for section, options in groups.items():
            if (near or tight) and name == "SkyrimPrefs.ini":
                if section == "LOD":
                    options = dict(options, fLODFadeOutMultObjects=0.3, fLODFadeOutMultItems=0.2)
                    if tight:
                        options = dict(options, fLODFadeOutMultActors=1.2,
                                       fLODFadeOutMultObjects=0.2, fLODFadeOutMultItems=0.1)
                elif section == "TerrainManager":
                    options = dict(options, fTreeLoadDistance=1024, fBlockMaximumDistance=4096)
            actual = next((s for s in cfg.sections() if s.lower() == section.lower()), section)
            if not cfg.has_section(actual):
                cfg.add_section(actual)
            for key, val in options.items():
                for old in list(cfg[actual]):
                    if old.lower() == key.lower():
                        cfg.remove_option(actual, old)
                cfg.set(actual, key, str(val))
        files.append((path, cfg))
    for path, cfg in files:
        backup = path.with_suffix(path.suffix + ".before-minimum")
        if not backup.exists():
            copyfile(path, backup)
        temp = path.with_suffix(path.suffix + ".rgds-new")
        with temp.open("w", encoding="latin1", newline="\r\n") as f:
            cfg.write(f, space_around_delimiters=False)
        temp.replace(path)
        print(path)


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] not in ("--near", "--tight")):
        sys.exit("Usage: python3 minimum.py /data/roms/ports/skyrim/save [--near|--tight]")
    apply(Path(sys.argv[1]), near=sys.argv[2:] == ["--near"], tight=sys.argv[2:] == ["--tight"])
