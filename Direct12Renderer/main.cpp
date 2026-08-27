#include <iostream>
#include <windows.h>
#include <wrl.h>
#include <tchar.h>
#include "directx/d3dx12.h"
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3d12shader.h>
#include <d3dcompiler.h>
#include <vector>
#include <DirectXMath.h>
#include "camera.h"
#include <time.h>
#include <thread>

bool QuitFlag = false;

void ProcessKeyMessage(camera* cptr, float dt) {
	BYTE KeyState[256];
	const float speed = 6.0f;
	SHORT ret = 0;

	ret = GetAsyncKeyState('A');
	if (ret & 0x8000)cptr->stepSide(-speed * dt);

	ret = GetAsyncKeyState('S');
	if (ret & 0x8000)cptr->stepForwardInSpace(-speed * dt);

	ret = GetAsyncKeyState('D');
	if (ret & 0x8000)cptr->stepSide( speed * dt);

	ret = GetAsyncKeyState('W');
	if (ret & 0x8000)cptr->stepForwardInSpace( speed * dt);

	ret = GetAsyncKeyState(VK_SPACE);
	if (ret & 0x8000)cptr->liftInSpace( speed * dt);

	ret = GetAsyncKeyState(VK_SHIFT);
	if (ret & 0x8000)cptr->liftInSpace(-speed * dt);

	return;
}

void CALLBACK timerRoutine(PVOID lpParam, BOOLEAN TimerOrWaitFired) {
	ProcessKeyMessage(reinterpret_cast<camera*>(lpParam),1.0f / 165);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {

	switch (uMsg) {
	case WM_DESTROY: { 
		QuitFlag = true;
		PostQuitMessage(0);
		break; 
	}
	}
	return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

using namespace DirectX;

struct ConstantBuffer {
	XMFLOAT4X4 mat;
	float reserved[48];
};


struct VertexData {
	XMFLOAT3 position;
	XMFLOAT4 color;
	const static D3D12_INPUT_ELEMENT_DESC inputElementLayout[2];
};
const D3D12_INPUT_ELEMENT_DESC VertexData::inputElementLayout[] = {
	{ "Position", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
	{ "Color", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
};

void PrintMatrix(const XMFLOAT4X4& m) {
	wchar_t mat[200];
	swprintf(mat, 200, L"[%.3f %.3f %.3f %.3f]\n[%.3f %.3f %.3f %.3f]\n[%.3f %.3f %.3f %.3f]\n[%.3f %.3f %.3f %.3f]", 
		m._11, m._12, m._13, m._14, 
		m._21, m._22, m._23, m._24,
		m._31, m._32, m._33, m._34,
		m._41, m._42, m._43, m._44
		);
	MessageBox(0, mat, 0, 0);
}

void windMsgProcessor(void) {
	MSG msg;
	while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}
}


int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPSTR pCmdLine, _In_ int nCmdShow) {

	WNDCLASS wc = {
		.style = CS_HREDRAW | CS_VREDRAW,
		.lpfnWndProc = windowProc,
		.cbClsExtra = 0,
		.cbWndExtra = 0,
		.hInstance = hInstance,
		.hIcon = LoadIcon(0, IDI_APPLICATION),
		.hCursor = LoadCursor(0, IDC_ARROW),
		.hbrBackground = (HBRUSH)GetStockObject(NULL_BRUSH),
		.lpszMenuName = 0,
		.lpszClassName = L"D3DWndClass"
	};

	RegisterClass(&wc);

	int width = 1280, height = 960;

	HWND hwnd = CreateWindow(
		wc.lpszClassName,
		L"Renderer Window",
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		width,
		height,
		NULL,
		NULL,
		wc.hInstance,
		NULL
	);
	if (hwnd == nullptr) {
		MessageBox(0, L"Failed to create the window!", 0, 0);
		return 0;
	}
	ShowWindow(hwnd, nCmdShow);
	UpdateWindow(hwnd);
	

	//Resource Declaration:
	using namespace Microsoft::WRL;

	camera observer(width, height);

	UINT dxgiFactoryFlag = DXGI_CREATE_FACTORY_DEBUG;
	constexpr UINT m_frameBufferCount = 3;

	const wchar_t vertexShaderCsoFilePath[] = L"vertexShader.cso";
	const wchar_t pixelShaderCsoFilePath[] = L"pixelShader.cso";

	CD3DX12_VIEWPORT viewport = observer.getViewport();
	CD3DX12_RECT scissorRect(0, 0, width, height);

	ComPtr<ID3D12Debug> m_pDebugController = nullptr;
	ComPtr<IDXGIFactory5> m_pFactory = nullptr;
	ComPtr<IDXGIAdapter1> m_pAdapter = nullptr;
	ComPtr<ID3D12Device4> m_pDevice = nullptr;
	ComPtr<ID3D12CommandQueue> m_pCommandQueue = nullptr;
	ComPtr<ID3D12GraphicsCommandList> m_pCommandList = nullptr;
	std::vector<ComPtr<ID3D12CommandAllocator>> m_pCommandAllocator(m_frameBufferCount, nullptr);
	ComPtr<IDXGISwapChain1> m_pSwapChain1 = nullptr;
	ComPtr<IDXGISwapChain3> m_pSwapChain3 = nullptr;

	ComPtr<ID3D12DescriptorHeap> m_pRenderTargetDescHeap = nullptr;
	ComPtr<ID3D12DescriptorHeap> m_pDepthStencilDescHeap = nullptr;
	UINT64 RTVDescSize;
	UINT64 DSVDescSize;
	std::vector<ComPtr<ID3D12Resource>> m_pRenderTargets(m_frameBufferCount, nullptr);
	std::vector<ComPtr<ID3D12Resource>> m_pDepthStencils(m_frameBufferCount, nullptr);
	ComPtr<ID3D12Resource> m_pMatrices = nullptr;

	ComPtr<ID3D12RootSignature>	m_pRootSignature = nullptr;
	ComPtr<ID3D12PipelineState> m_pPipelineState = nullptr;
	ComPtr<ID3D12Resource> m_pVerticesBuffer = nullptr;
	ComPtr<ID3D12Resource> m_pIndicesBuffer = nullptr;
	ComPtr<ID3D12Fence> m_pFence = nullptr;
	UINT64 m_fenceValue[m_frameBufferCount] = {0};
	UINT64 m_currentFenceValue = 0;

	HANDLE timerQueue = CreateTimerQueue();
	HANDLE timer = NULL;

	VertexData vertices[] = {
		{XMFLOAT3(0.5f, -0.5f, 0.0f), XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f)},
		{XMFLOAT3(-0.5f, -0.5f, 0.0f), XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f)},
		{XMFLOAT3(0.5f, 0.5f, 0.0f), XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f)},
		{XMFLOAT3(-0.5f, 0.5f, 0.0f), XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f)},
		{XMFLOAT3(0.5f, -0.5f, 1.0f), XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f)},
		{XMFLOAT3(-0.5f, -0.5f, 1.0f), XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f)},
		{XMFLOAT3(0.5f, 0.5f, 1.0f), XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f)},
		{XMFLOAT3(-0.5f, 0.5f, 1.0f), XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f)}
	};
	ConstantBuffer transformation;

	UINT indices[] = { 0, 1, 2, 1, 2, 3,
					   1, 3, 5, 5, 7, 3,
					   2, 3, 7, 2, 6, 7,
					   4, 5, 6, 5, 6, 7,
					   0, 1, 4, 5, 4, 1,
					   0, 4, 2, 4, 2, 6
	};

	D3D12_VERTEX_BUFFER_VIEW verticesBufferView = {};
	D3D12_INDEX_BUFFER_VIEW indicesBufferView = {};

	transformation.mat = observer.getMatrices();
	for (unsigned int i = 0; i < _countof(transformation.reserved); ++i) {
		transformation.reserved[i] = 0.0f;
	}

	if (timerQueue == NULL) {
		MessageBox(0, L"Failed to create timer queue!", 0, 0);
		return 0;
	}
	bool ret = CreateTimerQueueTimer(&timer, timerQueue, timerRoutine, reinterpret_cast<PVOID>(&observer), 2000, 1000 / 165, 0);
	if (ret == false) {
		MessageBox(0, L"Failed to create timer!", 0, 0);
		return 0;
	}

	//Resource Initialization:
	HRESULT hr = D3D12GetDebugInterface(__uuidof(ID3D12Debug), reinterpret_cast<void**>(m_pDebugController.GetAddressOf()));
	if (hr != S_OK) return 0;
	m_pDebugController->EnableDebugLayer();


	hr = CreateDXGIFactory2(dxgiFactoryFlag, __uuidof(IDXGIFactory5), reinterpret_cast<void**>(m_pFactory.GetAddressOf()));
	if (hr != S_OK) { return 0; }

	m_pFactory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);

	int adapterIndex = 0;

	while (m_pFactory->EnumAdapters1(adapterIndex++, m_pAdapter.GetAddressOf()) != DXGI_ERROR_NOT_FOUND) {

		DXGI_ADAPTER_DESC1 adapterDesc;
		m_pAdapter->GetDesc1(&adapterDesc);
		if (adapterDesc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;

		hr = D3D12CreateDevice(m_pAdapter.Get(), D3D_FEATURE_LEVEL_12_1, __uuidof(ID3D12Device4), nullptr);

		if (hr == S_OK) {
			break;
		}
	}

	hr = D3D12CreateDevice(m_pAdapter.Get(), D3D_FEATURE_LEVEL_12_1, __uuidof(ID3D12Device4), reinterpret_cast<void**>(m_pDevice.GetAddressOf()));
	if (hr != S_OK) { return 0; }

	D3D12_COMMAND_QUEUE_DESC cqDesc = {
		.Type = D3D12_COMMAND_LIST_TYPE_DIRECT
	};

	hr = m_pDevice->CreateCommandQueue(&cqDesc, __uuidof(ID3D12CommandQueue), reinterpret_cast<void**>(m_pCommandQueue.GetAddressOf()));
	if (hr != S_OK) { 
		MessageBox(0, L"Failed to create command queue!", 0, 0);
		return 0; 
	}

	DXGI_SAMPLE_DESC samDesc = {
		.Count = 1,
		.Quality = 0
	};

	DXGI_SWAP_CHAIN_DESC1 scDesc = {
		.Width = static_cast<UINT>(width),
		.Height = static_cast<UINT>(height),
		.Format = DXGI_FORMAT_R8G8B8A8_UNORM,
		.SampleDesc = samDesc,
		.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
		.BufferCount = m_frameBufferCount,
		.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
		.Flags = 0
	};
	hr = m_pFactory->CreateSwapChainForHwnd(m_pCommandQueue.Get(), hwnd, &scDesc, nullptr, nullptr, m_pSwapChain1.GetAddressOf());
	if (hr != S_OK) { 
		wchar_t err_info[100];
		swprintf(err_info, 100, L"Error code: %x", hr);
		MessageBox(0, err_info, 0, 0);
		return 0;
	
	}
	hr = m_pSwapChain1.As(&m_pSwapChain3);
	if (hr != S_OK) { return 0; }

	//RTV
	D3D12_DESCRIPTOR_HEAP_DESC RTVHeapDesc = {
		.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
		.NumDescriptors = m_frameBufferCount,
		.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE
	};

	hr = m_pDevice->CreateDescriptorHeap(&RTVHeapDesc, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(m_pRenderTargetDescHeap.GetAddressOf()));
	if (hr != S_OK) { MessageBox(0, L"Failed to create descriptor heap!", 0, 0); return 0; }
	CD3DX12_CPU_DESCRIPTOR_HANDLE RTVDescHandler(m_pRenderTargetDescHeap->GetCPUDescriptorHandleForHeapStart());

	RTVDescSize = m_pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

	for (int i = 0; i < m_pRenderTargets.size(); ++i) {
		hr = m_pSwapChain3->GetBuffer(i, __uuidof(ID3D12Resource), reinterpret_cast<void**>(m_pRenderTargets[i].GetAddressOf()));
		if (hr != S_OK) { return 0; }
		m_pDevice->CreateRenderTargetView(m_pRenderTargets[i].Get(), nullptr, RTVDescHandler);
		RTVDescHandler.Offset(1, RTVDescSize);
	}

	//DSV
	D3D12_DESCRIPTOR_HEAP_DESC DSVHeapDesc = {
		.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV,
		.NumDescriptors = m_frameBufferCount,
		.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE
	};
	hr = m_pDevice->CreateDescriptorHeap(&DSVHeapDesc, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(m_pDepthStencilDescHeap.GetAddressOf()));
	if (hr != S_OK) { MessageBox(0, L"Failed to create descriptor heap!", 0, 0); return 0; }

	D3D12_HEAP_PROPERTIES DSVHeapProperties = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
	D3D12_RESOURCE_DESC DSVResDesc = CD3DX12_RESOURCE_DESC::Tex2D(DXGI_FORMAT_D24_UNORM_S8_UINT, width, height);
	DSVResDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

	CD3DX12_CPU_DESCRIPTOR_HANDLE DSVDescHandler(m_pDepthStencilDescHeap->GetCPUDescriptorHandleForHeapStart());

	DSVDescSize = m_pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);

	for (int i = 0; i < m_pDepthStencils.size(); ++i) {
		hr = m_pDevice->CreateCommittedResource(&DSVHeapProperties, D3D12_HEAP_FLAG_NONE, &DSVResDesc, D3D12_RESOURCE_STATE_DEPTH_WRITE, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(m_pDepthStencils[i].GetAddressOf()));
		if (hr != S_OK) {
			wchar_t err[100];
			swprintf(err, 100, L"error: %x", hr);
			MessageBox(0, err, 0, 0);
			return 0;
		}
		m_pDevice->CreateDepthStencilView(m_pDepthStencils[i].Get(), nullptr, DSVDescHandler);
		DSVDescHandler.Offset(1, DSVDescSize);
	}

	//Constant buffer to store transformation matrices
	D3D12_HEAP_PROPERTIES CBHeapProperties = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
	D3D12_RESOURCE_DESC CBResDesc = CD3DX12_RESOURCE_DESC::Buffer(sizeof(ConstantBuffer));
	hr = m_pDevice->CreateCommittedResource(&CBHeapProperties, D3D12_HEAP_FLAG_NONE, &CBResDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(m_pMatrices.GetAddressOf()));
	if (hr != S_OK) {
		wchar_t err[100];
		swprintf(err, 100, L"Failed to create constant buffer! Error: %x", hr);
		return 0;
	}
	void* mBeginPtr = nullptr;
	m_pMatrices->Map(0, nullptr, &mBeginPtr);
	
	CD3DX12_ROOT_PARAMETER rootParameters;
	rootParameters.InitAsConstantBufferView(0);
	CD3DX12_DESCRIPTOR_RANGE descRange[3];

	//descRange[0].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0);

	ComPtr<ID3DBlob> rootSignature = nullptr;
	ComPtr<ID3DBlob> error = nullptr;

	D3D12_ROOT_SIGNATURE_DESC rootSignatureDesc = {
		.NumParameters = 1,
		.pParameters = &rootParameters,
		.NumStaticSamplers = 0,
		.pStaticSamplers = nullptr,
		.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT
	};
	
	hr = D3D12SerializeRootSignature(&rootSignatureDesc, D3D_ROOT_SIGNATURE_VERSION_1, rootSignature.GetAddressOf(), error.GetAddressOf());
	if (hr != S_OK) { return 0; }
	hr = m_pDevice->CreateRootSignature(0, rootSignature->GetBufferPointer(), rootSignature->GetBufferSize(), __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(m_pRootSignature.GetAddressOf()));
	if (hr != S_OK) { 
		wchar_t err[100];
		hr = m_pDevice->GetDeviceRemovedReason();
		swprintf(err, 100, L"error : %x", hr);
		MessageBox(0, err, 0, 0);
		return 0; 
	}

	ComPtr<ID3DBlob> vertexShaderBlob = nullptr;
	ComPtr<ID3DBlob> pixelShaderBlob = nullptr;

	hr = D3DReadFileToBlob(vertexShaderCsoFilePath, vertexShaderBlob.GetAddressOf());
	if (hr != S_OK) { return 0; }
	hr = D3DReadFileToBlob(pixelShaderCsoFilePath, pixelShaderBlob.GetAddressOf());
	if (hr != S_OK) { return 0; }
	
	D3D12_DEPTH_STENCIL_DESC DSDesc = {
		.DepthEnable = TRUE,
		.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL,
		.DepthFunc = D3D12_COMPARISON_FUNC_LESS,
		.StencilEnable = FALSE
	};

	D3D12_GRAPHICS_PIPELINE_STATE_DESC psDesc = {
		.pRootSignature = m_pRootSignature.Get(),
		.VS = CD3DX12_SHADER_BYTECODE(vertexShaderBlob.Get()),
		.PS = CD3DX12_SHADER_BYTECODE(pixelShaderBlob.Get()),
		.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT),
		.SampleMask = UINT_MAX,
		.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT),
		.DepthStencilState = DSDesc,
		.InputLayout = {VertexData::inputElementLayout, _countof(VertexData::inputElementLayout)},
		.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
		.NumRenderTargets = 1,
		.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT,
		.SampleDesc = {.Count = 1}
	};

	psDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
	hr = m_pDevice->CreateGraphicsPipelineState(&psDesc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(m_pPipelineState.GetAddressOf()));
	if (hr != S_OK) { MessageBox(0, L"Failed to create pipeline state!", 0, 0); return 0; }


	D3D12_HEAP_PROPERTIES VtsHeapProperties = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
	D3D12_RESOURCE_DESC verticesDesc = CD3DX12_RESOURCE_DESC::Buffer(sizeof(vertices));
	hr = m_pDevice->CreateCommittedResource(&VtsHeapProperties, D3D12_HEAP_FLAG_NONE, &verticesDesc, D3D12_RESOURCE_STATE_GENERIC_READ,
		nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(m_pVerticesBuffer.GetAddressOf()));
	if (hr != S_OK) return 0;

	D3D12_HEAP_PROPERTIES IdxHeapProperties = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
	D3D12_RESOURCE_DESC indicesDesc = CD3DX12_RESOURCE_DESC::Buffer(sizeof(indices));
	hr = m_pDevice->CreateCommittedResource(&IdxHeapProperties, D3D12_HEAP_FLAG_NONE, &indicesDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, 
		__uuidof(ID3D12Resource), reinterpret_cast<void**>(m_pIndicesBuffer.GetAddressOf()));
	if (hr != S_OK) return 0;

	D3D12_RANGE range = {0, 0};
	UINT8* vBeginPtr = nullptr;
	UINT8* iBeginPtr = nullptr;
	hr = m_pVerticesBuffer->Map(0, &range, reinterpret_cast<void**>(&vBeginPtr));
	if (hr != S_OK) return 0;
	hr = m_pIndicesBuffer->Map(0, &range, reinterpret_cast<void**>(&iBeginPtr));
	if (hr != S_OK) return 0;

	memcpy(vBeginPtr, vertices, sizeof(vertices));
	memcpy(iBeginPtr, indices, sizeof(indices));

	m_pVerticesBuffer->Unmap(0, nullptr);
	m_pIndicesBuffer->Unmap(0, nullptr);

	verticesBufferView.BufferLocation = m_pVerticesBuffer->GetGPUVirtualAddress();
	verticesBufferView.SizeInBytes = sizeof(vertices);
	verticesBufferView.StrideInBytes = sizeof(VertexData);

	indicesBufferView.BufferLocation = m_pIndicesBuffer->GetGPUVirtualAddress();
	indicesBufferView.SizeInBytes = sizeof(indices);
	indicesBufferView.Format = DXGI_FORMAT_R32_UINT;

	for (unsigned int i = 0; i < m_frameBufferCount; ++i) {
		hr = m_pDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), reinterpret_cast<void**>(m_pCommandAllocator[i].GetAddressOf()));
		if (hr != S_OK) {
			return 0;
			MessageBox(0, L"Failed to create command allocator!", 0, 0);
		};
	}
	hr = m_pDevice->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_pCommandAllocator[0].Get(), m_pPipelineState.Get(), __uuidof(ID3D12GraphicsCommandList), reinterpret_cast<void**>(m_pCommandList.GetAddressOf()));
	if (hr != S_OK) {
		MessageBox(0, L"Failed to create command list!", 0, 0);
		return 0;
	}

	hr = m_pDevice->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), reinterpret_cast<void**>(m_pFence.GetAddressOf()));
	if (hr != S_OK) {
		MessageBox(0, L"Failed to create fence!", 0, 0);
		return 0;
	}
	HANDLE hFenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
	if (hFenceEvent == nullptr) {
		MessageBox(0, L"Failed to create fence event!", 0, 0);
		return 0;
	}

	int currentFrame = m_frameBufferCount - 1;
	//The main loop:
	while (!QuitFlag)
	{
		clock_t start, end;
		start = clock();

		windMsgProcessor();

		currentFrame = (currentFrame + 1) % m_frameBufferCount;
		//判断分配器命令是否已经执行完毕
		if (m_pFence->GetCompletedValue() < m_fenceValue[currentFrame] and m_fenceValue[currentFrame] != 0) {
			hr = m_pFence->SetEventOnCompletion(m_fenceValue[currentFrame], hFenceEvent);
			if (hr != S_OK) return 0;
			WaitForSingleObject(hFenceEvent, INFINITE);
		}
		//如果是第一帧则跳过
		if (m_fenceValue[currentFrame] != 0) {
			hr = m_pCommandAllocator[currentFrame]->Reset();
			if (hr != S_OK) {
				wchar_t err[100];
				swprintf(err, 100, L"Failed to reset command allocator! Error: %x, current frame: %d", hr, currentFrame);
				MessageBox(0, err, 0, 0);
				return 0;
			}
		}
		if (m_fenceValue[0] != 0) {
			hr = m_pCommandList->Reset(m_pCommandAllocator[currentFrame].Get(), m_pPipelineState.Get());
			if (hr != S_OK) {
				MessageBox(0, L"Failed to reset command list!", 0, 0);
				return 0;
			}
		}
		
		//开始录制命令
		m_pCommandList->SetGraphicsRootSignature(m_pRootSignature.Get());
		m_pCommandList->RSSetViewports(1, &viewport);
		m_pCommandList->RSSetScissorRects(1, &scissorRect);

		CD3DX12_RESOURCE_BARRIER RTVBarrier = CD3DX12_RESOURCE_BARRIER::Transition(m_pRenderTargets[currentFrame].Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
		m_pCommandList->ResourceBarrier(1, &RTVBarrier);

		CD3DX12_CPU_DESCRIPTOR_HANDLE RTVHandler(m_pRenderTargetDescHeap->GetCPUDescriptorHandleForHeapStart(), currentFrame, RTVDescSize);
		CD3DX12_CPU_DESCRIPTOR_HANDLE DSVHandler(m_pDepthStencilDescHeap->GetCPUDescriptorHandleForHeapStart(), currentFrame, DSVDescSize);

		m_pCommandList->OMSetRenderTargets(1, &RTVHandler, FALSE, &DSVHandler);
		const float color[4] = {0.0f, 0.0f, 0.0f, 1.0f};

		m_pCommandList->ClearRenderTargetView(RTVHandler, color, 0, nullptr);
		m_pCommandList->ClearDepthStencilView(DSVHandler, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0.0f, 0, nullptr);

		transformation.mat = observer.getMatrices();

		memcpy(mBeginPtr, &transformation, sizeof(transformation));

		m_pCommandList->SetGraphicsRootConstantBufferView(0, m_pMatrices->GetGPUVirtualAddress());

		m_pCommandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
		m_pCommandList->IASetVertexBuffers(0, 1, &verticesBufferView);
		m_pCommandList->IASetIndexBuffer(&indicesBufferView);
		
		m_pCommandList->DrawIndexedInstanced(_countof(indices), 1, 0, 0, 0);

		RTVBarrier = CD3DX12_RESOURCE_BARRIER::Transition(m_pRenderTargets[currentFrame].Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);

		m_pCommandList->ResourceBarrier(1, &RTVBarrier);

		
		hr = m_pCommandList->Close();
		if (hr != S_OK) { 
			wchar_t err[100];
			swprintf(err, 100, L"Failed to close command list! Error: %x, current frame: %d", hr, currentFrame);
			MessageBox(0, err, 0, 0);
			return 0; 
		}

		ID3D12CommandList* ppCommandLists[] = {m_pCommandList.Get()};
		m_pCommandQueue->ExecuteCommandLists(_countof(ppCommandLists), ppCommandLists);
		hr = m_pSwapChain3->Present(1, 0);
		if (hr != S_OK) {
			MessageBox(0, L"Failed to present!", 0, 0);
			return 0;
		}
		//命令录制提交完毕，给这一帧打上新标签
		++m_currentFenceValue;
		m_fenceValue[currentFrame] = m_currentFenceValue;
		hr = m_pCommandQueue->Signal(m_pFence.Get(), m_currentFenceValue);
		if (hr != S_OK) {
			MessageBox(0, L"Failed to signal!", 0, 0);
			return 0;
		}

		end = clock();
		clock_t duration = end - start;
		float fps = (duration == 0) ? 1000.0f : 1000.0 / duration;
		
		
		wchar_t fps_info[20];
		swprintf(fps_info, 20, L"%.2f", fps);
		SetWindowText(hwnd, fps_info);

	}
	m_pMatrices->Unmap(0, nullptr);

	return 0;
}