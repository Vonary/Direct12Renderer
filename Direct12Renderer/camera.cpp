#include "camera.h"
#include <math.h>

using namespace DirectX;


camera::camera(float width, float height)
{
	m_height = height;
	m_width = width;

	m_yaw = 0.0f;
	m_pitch = 0.0f;

	m_up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
	m_forward = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);

	m_position = XMVectorSet(2.0f, 2.0f, -10.0f, 0.0f);

	m_persMatrix = XMMatrixPerspectiveFovLH(DirectX::XM_PIDIV4, width / height, 0.1f, 100.0f);

	m_viewport = CD3DX12_VIEWPORT(0.0f, 0.0f, width, height);
}

DirectX::XMVECTOR camera::getPosition() const
{
	return m_position;
}

DirectX::XMMATRIX camera::getViewMatrix() const
{
	return XMMatrixLookAtLH(m_position, m_position + m_forward, m_up);
}

DirectX::XMMATRIX camera::getPersMatrix() const
{
	return m_persMatrix;
}

DirectX::XMFLOAT4X4 camera::getMatrices() const
{
	XMFLOAT4X4 ret;
	XMMATRIX mvp = getViewMatrix() * getPersMatrix();
	XMStoreFloat4x4(&ret, XMMatrixTranspose(getViewMatrix() * getPersMatrix()));
	return ret;
	//return XMFLOAT4X4(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
}

CD3DX12_VIEWPORT camera::getViewport() const
{
	return m_viewport;
}

void camera::incYaw(float delta)
{
	m_yaw += delta;
	updateUpAndForward();
}

void camera::incPitch(float delta)
{
	m_pitch += delta;
	updateUpAndForward();
}

void camera::stepSide(float delta)
{
	XMVECTOR inc = delta * XMVector3Cross(m_forward, m_up);
	m_position += inc;
	m_position = XMVectorSetW(m_position, 0.0f);
}

void camera::stepForwardOnGround(float delta)
{
	XMVECTOR inc = delta * XMVector3Normalize(XMVectorSet(XMVectorGetX(m_forward), 0.0f, XMVectorGetZ(m_forward), 1.0f));
	m_position += inc;
	m_position = XMVectorSetW(m_position, 0.0f);
}

void camera::stepForwardInSpace(float delta)
{
	XMVECTOR inc = delta * m_forward;
	m_position += inc;
	m_position = XMVectorSetW(m_position, 0.0f);
}

void camera::liftFromGround(float delta)
{
	m_position = XMVectorSetY(m_position, delta + XMVectorGetY(m_position));
}

void camera::liftInSpace(float delta)
{
	XMVECTOR inc = delta * m_up;
	m_position += inc;
	m_position = XMVectorSetW(m_position, 0.0f);
}

void camera::setPosition(const DirectX::XMVECTOR& newPos)
{
	m_position = newPos;
}

void camera::updateUpAndForward()
{
	constexpr float coef = 3.14159 / 180.0;
	XMVECTOR right = XMVectorSet(cos(coef * m_yaw), 0.0f, sin(coef * m_yaw), 1.0f);
	float c = cos(coef * m_pitch);
	m_forward = XMVectorSet(-c * sin(coef * m_yaw), sin(coef * m_pitch), c * cos(coef * m_yaw), 1.0f);
	m_up = XMVector3Cross(right, m_forward);
}
