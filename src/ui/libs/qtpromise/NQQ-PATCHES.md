# Notepadqq changes to QtPromise

This directory holds QtPromise 0.7.0 (https://github.com/simonbrunel/qtpromise), with these changes:

- `src/qtpromise/qpromise_p.h`: `PromiseValue` makes its shared pointer with `QSharedPointer<T>(new T(…))` instead of
  `QSharedPointer<T>::create(…)`. With optimisation, GCC 16 reports `-Wmaybe-uninitialized` in Qt's
  `qsharedpointer_impl.h` for every `create()`, which starts from `Qt::Uninitialized`: a false positive in Qt's code
  that a pragma cannot silence, as it points into Qt's header. A release build gave 141 of these warnings.
- `src/qtpromise/qpromiseresolver.h`: both `PromiseResolver::reject()` overloads check `m_d` before reading
  `m_d->promise`. `m_d` is never null, but GCC 16 cannot tell and reports `-Wnull-dereference` with optimisation.

To update: replace the directory with the new release, then apply the changes above again, or drop them if the
release no longer needs them.
