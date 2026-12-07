# DX7 (synth.h): MSFA, vendored in native/vendor/msfa (Apache-2.0, its CHANGES.md lists the changes).
set(_msfa ${SYNTH_DIR}/../../../vendor/msfa)
target_sources(pt-mutable PRIVATE
    ${_msfa}/dx7_scaling.cc ${_msfa}/env.cc ${_msfa}/exp2.cc ${_msfa}/fm_core.cc
    ${_msfa}/fm_op_kernel.cc ${_msfa}/lfo.cc ${_msfa}/pitchenv.cc ${_msfa}/sin.cc)
