# disc/

Files here are copied to the root of the disc, over the devkit's base files.
This README is left out.

- Put game data in subdirectories, such as `disc/gfx/`, and open it with a
  relative path: `LoadCel("gfx/hero.cel", MEMTYPE_CEL)`.
- `disc/BannerScreen` replaces the boot banner. Make one from a 320x240
  picture: `container/run.sh 3it to-banner -o disc/BannerScreen banner.png`.
- `disc/AppStartup` replaces the devkit's startup script. Copy the original
  first: `container/run.sh sh -c 'cp $TDO_DEVKIT_PATH/takeme/AppStartup disc/'`.
  In it you can turn on `sysload`, an on-screen CPU and DSP meter.

Never commit the devkit's `System/` directory or other Portfolio OS files.
The build takes them from the container image.
