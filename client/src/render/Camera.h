#pragma once
// Camera.h — Camera_SetupFrustum, SetMatrix.
void __cdecl Camera_SetupFrustum(float fov_w, float *cam_pos);
void __cdecl Camera_SetMatrix(float *cam_pos);

// La niebla del horizonte (Render_Scene3D): cuánta hay, 0..1, y a qué distancia tapa todo.
float Camera_FogWeight();
float Camera_FogEnd();
