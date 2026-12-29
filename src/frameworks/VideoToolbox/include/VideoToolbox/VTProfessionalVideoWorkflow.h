#ifndef _VTPROFESSIONALVIDEOWORKFLOW_H_
#define _VTPROFESSIONALVIDEOWORKFLOW_H_

#include <VideoToolbox/VTBase.h>

#ifdef __cplusplus
extern "C" {
#endif

VT_EXPORT void VTRegisterProfessionalVideoWorkflowVideoDecoders(void);
VT_EXPORT void VTRegisterProfessionalVideoWorkflowVideoEncoders(void);

#ifdef __cplusplus
}
#endif

#endif
