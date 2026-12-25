#pragma once
// Camera.h — Camera_SetupFrustum, SetMatrix.
void __cdecl Camera_SetupFrustum(float fov_w, float *cam_pos);
void __cdecl Camera_SetMatrix(float *cam_pos);

// La niebla del horizonte (Render_Scene3D): cuánta hay, 0..1, a qué distancia empieza y a
// cuál tapa todo.
float Camera_FogWeight();
float Camera_FogStart();
float Camera_FogEnd();
// Cuánto se ve (0..1) de lo que está a esa distancia de la cámara.
float Camera_Seen(float distance);
// Los brillos se dibujan después de la niebla: la luz de uno, con lo que ella deja pasar.
float* Camera_Hazed(float* light, const float* position);
