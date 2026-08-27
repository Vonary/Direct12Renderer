#pragma once

#include "directx/d3dx12.h"
#include <DirectXMath.h>
//形参中所涉及的角度参数均为角度制
class camera {
public:
	camera(float width, float height);

	[[nodiscard]] DirectX::XMVECTOR getPosition() const;
	[[nodiscard]] DirectX::XMMATRIX getViewMatrix() const;
	[[nodiscard]] DirectX::XMMATRIX getPersMatrix() const;

	[[nodiscard]] DirectX::XMFLOAT4X4 getMatrices() const;

	[[nodiscard]] CD3DX12_VIEWPORT getViewport() const;

	void incYaw(float delta);
	void incPitch(float delta);

	void stepSide(float delta);
	void stepForwardOnGround(float delta);
	void stepForwardInSpace(float delta);
	void liftFromGround(float delta);
	void liftInSpace(float delta);

	void setPosition(const DirectX::XMVECTOR& newPos);

private:
	void updateUpAndForward();

private:
	float m_width;
	float m_height;

	CD3DX12_VIEWPORT m_viewport;

	float m_yaw;					//偏航角(角度制)
	float m_pitch;					//俯仰角(角度制)
	DirectX::XMVECTOR m_up;
	DirectX::XMVECTOR m_forward;
	DirectX::XMVECTOR m_position;
	DirectX::XMMATRIX m_persMatrix;
};


