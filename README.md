# TMDB for FOS TV

Posters, wide pictures, summaries, ratings, casts, episode names and film series for the film library of FOS TV. Film series need FOS TV 0.9.18.

Each viewer enters a free API key of their own from themoviedb.org (*Settings > API*). It stays on the device. The titles found in file names are sent to TMDB.

This product uses the TMDB API but is not endorsed or certified by TMDB.

An app for [FOS TV](https://github.com/ferdisahin/fos-tv), installed from *Uygulamalar* on the home screen. [How apps work](https://github.com/ferdisahin/fos-tv/blob/main/docs/apps.md).

## Build

It needs GLib/GIO and the `sdk` folder of FOS TV, by default in `../fos-tv/sdk`.

```
make app
make test
```

The logo belongs to TMDB, from [its logo page](https://www.themoviedb.org/about/logos-attribution), and is only used to name the service.
