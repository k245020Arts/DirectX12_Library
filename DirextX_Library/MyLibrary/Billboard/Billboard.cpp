#include "Billboard.h"
#include "../RenderTarget/SceneLayout.h"
#include "../DescriptorHeap/DescriptorHeap.h"
#include "../VertexBuffer/VertexBuffer.h"
#include "../Engine/Engine.h"
#include "../ConstBuffer/ConstBuffer.h"
#include "../PipelineState/PipelineState.h"
#include "../RootSignature/RootSignature.h"
#include "../IndexBuffer/IndexBuffer.h"
#include "../Camera3D/Camera3D.h"

Billboard::Billboard()
{
	yBillBoard = true;
	uvRect = {};
}

Billboard::~Billboard()
{
}

ResultErrorHandle Billboard::Load(const std::string& _path)
{
	ResultErrorHandle::ErrorCode result = TextureLoader::GetInstance()->Load(_path);

	ResultErrorHandle handle;
	handle.SetErrorCode(result);

	TextureData* texture = TextureLoader::GetInstance()->Get(_path);

	if (texture == nullptr) {
		std::string error = _path + "こちらのパスがありません";
		//assert(false && error.c_str());
		return handle;
	}

	constBuffer.resize(FRAME_BUFFER_COUNT);
	billBoardCameraConstBuffer.resize(FRAME_BUFFER_COUNT);
	textureData = *texture;

	descriptorHandle = DescriptorHeap::GetInstance()->Register(TextureLoader::GetInstance(), _path);

	if (descriptorHandle == nullptr)
	{
		assert(false && "Descriptorの登録に失敗しました");
		return handle;
	}

	vertices.resize(4);
	//verticesの中心点を0,0,0にするために半分のサイズを取得
	const float width = handle.IsSuccess() ? static_cast<float>(texture->width) / 2.0f : 100;
	const float height = handle.IsSuccess() ? static_cast<float>(texture->height) / 2.0f : 100;

	if (handle.IsSuccess()) {
		textureSize.width = static_cast<LONG>(texture->width);
		textureSize.height = static_cast<LONG>(texture->height);
	}
	else {
		textureSize.width = 200;
		textureSize.height = 200;
	}

	vertices[0].position = { -width,  height, 0.0f };
	vertices[1].position = { width,  height, 0.0f };
	vertices[2].position = { width, -height, 0.0f };
	vertices[3].position = { -width, -height, 0.0f };

	vertices[0].color = { 1.0f, 1.0f, 1.0f, 1.0f };
	vertices[1].color = { 1.0f, 1.0f, 1.0f, 1.0f };
	vertices[2].color = { 1.0f, 1.0f, 1.0f, 1.0f };
	vertices[3].color = { 1.0f, 1.0f, 1.0f, 1.0f };

	vertices[0].uv = { 1.0f, 0.0f };
	vertices[1].uv = { 0.0f, 0.0f };
	vertices[2].uv = { 0.0f, 1.0f };
	vertices[3].uv = { 1.0f, 1.0f };

	//初期状態は画像のすべて表示
	uvRect = { 0.0f,0.0f,1.0f,1.0f };

	//fillMode = true;
	auto vertexSize = sizeof(Vertex) * std::size(vertices);
	auto vertexStride = sizeof(Vertex);
	vertexBuffer = std::make_unique<VertexBuffer>(vertexSize, vertexStride, vertices.data());
	if (!vertexBuffer->IsSuccess())
	{
		OutputDebugStringW(L"頂点バッファの生成に失敗\n");
	}

	//useIndex = false;
	//polygonSize = (UINT)vertices.size();

	std::vector<uint32_t> indices = { 0, 1, 2, 0, 2, 3 }; // これに書かれている順序で描画する

	// インデックスバッファの生成
	if (!indices.empty())
	{
		auto size = sizeof(uint32_t) * indices.size();

		indexBuffer = std::make_unique<IndexBuffer>(size, indices.data());

		//indexSize = (UINT)_indices.size();

		if (!indexBuffer->IsSuccess())
		{
			OutputDebugStringW(L"インデックスバッファの生成に失敗\n");
		}
	}

	for (size_t i = 0; i < FRAME_BUFFER_COUNT; i++)
	{
		constBuffer[i] = std::make_shared<ConstBuffer>(sizeof(MatrixTransform));
		if (!constBuffer[i]->IsValid())
		{
			OutputDebugStringW(L"変換行列用定数バッファの生成に失敗\n");
		}

		
		billBoardCameraConstBuffer[i] = std::make_shared<ConstBuffer>(sizeof(BillboardCamera));
		if (!billBoardCameraConstBuffer[i]->IsValid())
		{
			OutputDebugStringW(L"変換行列用定数バッファの生成に失敗\n");
		}
	}

	rootSignature = std::make_unique<RootSignature>();
	rootSignature->SetTextureRootSampler();
	if (!rootSignature->IsSuccess())
	{
		OutputDebugStringW(L"ルートシグネチャの生成に失敗\n");
	}

	SetPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, DefaultVsPath(), "TexVsMain", L"Shader/2DTextureShader/2DTexturePixelShader.hlsl", "TexPsMain");
	SetYBillBoardPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, L"Shader/2DTextureShader/BillboardYVertexShader.hlsl", "TexVsMain", L"Shader/2DTextureShader/2DTexturePixelShader.hlsl", "TexPsMain");
	SetAllBillBoardPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, L"Shader/2DTextureShader/BillboardAllVertexShader.hlsl", "TexVsMain", L"Shader/2DTextureShader/2DTexturePixelShader.hlsl", "TexPsMain");
	if (!handle.IsSuccess()) {
		pipelineState->ErrorStateChange();
	}

	CalculateBoundingBox();
	if (instanceBatch)
	{
		instanceBatch->SetLocalBounds(boundingBox);
		
	}
	SetCurrentPipeLineState();
	return handle;
}

ShaderPipelineParams Billboard::GetShaderPipelineParams() const
{
	ShaderPipelineParams params;
	params.rootSignature = rootSignature ? rootSignature->Get() : nullptr; // Load（Init）で作られる
	params.inputLayout = CurrentInputLayout();
	params.topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	params.fillMode = D3D12_FILL_MODE_SOLID;
	params.renderTargetFormats = SceneLayout::Formats; // シーン描画はマルチレンダーターゲット
	params.renderTargetCount = SceneLayout::Count;
	params.extraTargetOutput = false;                   // Bloom ターゲットにも出力する（通常のシェーダーと同じ）
	params.constantRootIndex = 2;          // SetPBRRootSignature / SetModelRootSignature の b8
	params.defaultVsPath = DefaultVsPath();
	params.defaultVsEntry = "TexVsMain";
	return params;
}

void Billboard::SetBillBoardType(bool _yBillboard)
{
	yBillBoard = _yBillboard;
	//描画パイプラインも切り替え
	SetCurrentPipeLineState();
}

void Billboard::SetPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology, std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint)
{
	pipelineState = std::make_shared<PipelineState>(topology);
	pipelineState->SetInputLayout(CurrentInputLayout());
	pipelineState->SetRootSignature(rootSignature->Get());
	pipelineState->SetDrawLayOut(D3D12_FILL_MODE_SOLID);
	pipelineState->SetVS(_VSfilePath, _VSentryPoint);
	pipelineState->SetPS(_PSfilePath, _PSentryPoint);
	// シーン描画はマルチレンダーターゲット。このシェーダーは Bloom ターゲットへ出力しない
	// (SetExtraTargetOutput を false のままにして、Bloom ターゲットを変更しない = 半透明の後ろの光が見える)
	pipelineState->SetRenderTargetFormats(SceneLayout::Formats, SceneLayout::Count);
	pipelineState->Create();

	if (!pipelineState->IsSuccess())
	{
		OutputDebugStringW(L"パイプラインステートの生成に失敗\n");
	}
}

void Billboard::SetYBillBoardPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology, std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint)
{
	yBillBoardPipelineState = std::make_shared<PipelineState>(topology);

	yBillBoardPipelineState->SetInputLayout(CurrentInputLayout());
	yBillBoardPipelineState->SetRootSignature(rootSignature->Get());
	yBillBoardPipelineState->SetDrawLayOut(D3D12_FILL_MODE_SOLID);

	yBillBoardPipelineState->SetVS(_VSfilePath, _VSentryPoint);
	yBillBoardPipelineState->SetPS(_PSfilePath, _PSentryPoint);

	yBillBoardPipelineState->SetRenderTargetFormats(SceneLayout::Formats,SceneLayout::Count);

	yBillBoardPipelineState->Create();

	if (!yBillBoardPipelineState->IsSuccess())
	{
		OutputDebugStringW(L"Y軸ビルボード用パイプラインステートの生成に失敗\n");
	}
}

void Billboard::SetAllBillBoardPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE topology, std::wstring _VSfilePath, std::string _VSentryPoint, std::wstring _PSfilePath, std::string _PSentryPoint)
{
	allBillBoardPipelineState = std::make_shared<PipelineState>(topology);

	allBillBoardPipelineState->SetInputLayout(CurrentInputLayout());
	allBillBoardPipelineState->SetRootSignature(rootSignature->Get());
	allBillBoardPipelineState->SetDrawLayOut(D3D12_FILL_MODE_SOLID);

	allBillBoardPipelineState->SetVS(_VSfilePath, _VSentryPoint);
	allBillBoardPipelineState->SetPS(_PSfilePath, _PSentryPoint);

	allBillBoardPipelineState->SetRenderTargetFormats(SceneLayout::Formats,SceneLayout::Count);

	allBillBoardPipelineState->Create();

	if (!allBillBoardPipelineState->IsSuccess())
	{
		OutputDebugStringW(L"全方向ビルボード用パイプラインステートの生成に失敗\n");
	}
}

DirectX::XMMATRIX Billboard::YBillBoardMatrix(const Camera3D* _camera)
{
	const Vector3 cameraUpVec = _camera->GetUpVec();
	const DirectX::XMVECTOR upVec = DirectX::XMVectorSet(cameraUpVec.x, cameraUpVec.y, cameraUpVec.z, 0.0f);
	const Vector3 cameraPosVec3 = _camera->GetPosition();
	const DirectX::XMVECTOR cameraPosition = DirectX::XMVectorSet(cameraPosVec3.x, cameraPosVec3.y, cameraPosVec3.z, 0.0f);

	const  DirectX::XMVECTOR dist = DirectX::XMVectorSet(cameraPosVec3.x - transform.position.x, 0.0f, cameraPosVec3.z - transform.position.z, 0.0f);

	const DirectX::XMVECTOR forward = DirectX::XMVector3Normalize(dist);

	// 右方向を計算
	DirectX::XMVECTOR right = DirectX::XMVector3Cross(upVec, forward);

	right = DirectX::XMVector3Normalize(right);

	// ベクトルをXMFLOAT3に変換
	Vector3 rightVec;
	Vector3 forwardVec;

	DirectX::XMStoreFloat3(&rightVec, right);
	DirectX::XMStoreFloat3(&forwardVec, forward);

	const DirectX::XMMATRIX rotation = DirectX::XMMatrixSet(
		rightVec.x, rightVec.y, rightVec.z, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f,
		forwardVec.x, forwardVec.y, forwardVec.z, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f
	);

	return rotation;
}

DirectX::XMMATRIX Billboard::AllBillBoardMatrix(const Camera3D* _camera)
{
	//カメラのアップベクトルを取得
	const Vector3 cameraUpVecVector3 = _camera->GetUpVec();
	const DirectX::XMVECTOR cameraUpVec = DirectX::XMVectorSet(cameraUpVecVector3.x, cameraUpVecVector3.y, cameraUpVecVector3.z, 0.0f);
	const Vector3 cameraPosVec3 = _camera->GetPosition();
	const DirectX::XMVECTOR cameraPosition = DirectX::XMVectorSet(cameraPosVec3.x, cameraPosVec3.y, cameraPosVec3.z, 0.0f);

	const  DirectX::XMVECTOR dist = DirectX::XMVectorSet(cameraPosVec3.x - transform.position.x, cameraPosVec3.y - transform.position.y, cameraPosVec3.z - transform.position.z, 0.0f);

	const DirectX::XMVECTOR forward = DirectX::XMVector3Normalize(dist);

	// 右方向を計算
	DirectX::XMVECTOR right = DirectX::XMVector3Cross(cameraUpVec, forward);

	right = DirectX::XMVector3Normalize(right);

	// カメラの方向に直交する上方向を求める
	const DirectX::XMVECTOR up = DirectX::XMVector3Normalize(DirectX::XMVector3Cross(forward, right));

	// ベクトルをXMFLOAT3に変換
	Vector3 rightVec;
	Vector3 forwardVec;
	Vector3 upVec;

	DirectX::XMStoreFloat3(&rightVec, right);
	DirectX::XMStoreFloat3(&forwardVec, forward);
	DirectX::XMStoreFloat3(&upVec, up);

	const DirectX::XMMATRIX rotation = DirectX::XMMatrixSet(
		rightVec.x, rightVec.y, rightVec.z, 0.0f,
		upVec.x, upVec.y, upVec.z, 0.0f,
		forwardVec.x, forwardVec.y, forwardVec.z, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f
	);

	return rotation;
}

void Billboard::SetCurrentPipeLineState()
{
	if (instanceBatch)
	{
		if (yBillBoard)
		{
			currentPipelineState = yBillBoardPipelineState;
		}
		else {
			currentPipelineState = allBillBoardPipelineState;
		}
	}
	else {
		currentPipelineState = pipelineState;
	}
}


void Billboard::VertexMapping(const Camera3D* _camera)
{
	const DirectX::XMMATRIX rotation = yBillBoard ? YBillBoardMatrix(_camera) : AllBillBoardMatrix(_camera);

	Vector3 scale = transform.scale;
	Vector3 position = transform.position;

	// ワールド行列の計算
	Matrix world = DirectX::XMMatrixScaling(scale.x, scale.y, scale.z)
		* rotation
		* DirectX::XMMatrixTranslation(position.x, position.y, position.z);

	for (size_t i = 0; i < FRAME_BUFFER_COUNT; i++)
	{
		auto ptr = constBuffer[i]->GetPtr<MatrixTransform>();
		ptr->World = world;
		ptr->View = _camera->GetViewMatrix();
		ptr->Proj = _camera->GetProjectionMatrix();
		ptr->uvRect = uvRect;

		auto billPtr = billBoardCameraConstBuffer[i]->GetPtr<BillboardCamera>();
		Vector4 cameraPos = Vector4(_camera->GetPosition().x, _camera->GetPosition().y, _camera->GetPosition().z, 1.0f);
		billPtr->billboardCameraPosition = cameraPos;
		Vector4 upVec = Vector4(_camera->GetUpVec().x, _camera->GetUpVec().y, _camera->GetUpVec().z, 1.0f);
		billPtr->billboardCameraUp = upVec;
	}

	// ワールド空間のAABBを初期化
	worldBoundingBox.min.x = FLT_MAX;
	worldBoundingBox.min.y = FLT_MAX;
	worldBoundingBox.min.z = FLT_MAX;

	worldBoundingBox.max.x = -FLT_MAX;
	worldBoundingBox.max.y = -FLT_MAX;
	worldBoundingBox.max.z = -FLT_MAX;

	if (instanceBatch)
	{
		// インスタンスごとにカリングして、画面内のものだけを GPU に送る(Object3DManager::Update が先に視錐台を更新している)
		instanceBatch->CullMain(Object3DManager::GetInstance()->GetFrustumCulling(), Engine::GetInstance()->CurrentBackBufferIndex(), false);

		// Object3DManager::Draw のオブジェクト単位のカリングには、全インスタンスを囲む AABB を使う
		worldBoundingBox = instanceBatch->GetWholeBounds();
		return;
	}

	Vector3 corners[8] =
	{
		Vector3(boundingBox.min.x, boundingBox.min.y, boundingBox.min.z),
		Vector3(boundingBox.max.x, boundingBox.min.y, boundingBox.min.z),
		Vector3(boundingBox.min.x, boundingBox.max.y, boundingBox.min.z),
		Vector3(boundingBox.max.x, boundingBox.max.y, boundingBox.min.z),
		Vector3(boundingBox.min.x, boundingBox.min.y, boundingBox.max.z),
		Vector3(boundingBox.max.x, boundingBox.min.y, boundingBox.max.z),
		Vector3(boundingBox.min.x, boundingBox.max.y, boundingBox.max.z),
		Vector3(boundingBox.max.x, boundingBox.max.y, boundingBox.max.z)
	};

	for (int i = 0; i < 8; i++)
	{
		corners[i] = world.TransformPoint(corners[i]);

		worldBoundingBox.min.x = min(worldBoundingBox.min.x, corners[i].x);
		worldBoundingBox.min.y = min(worldBoundingBox.min.y, corners[i].y);
		worldBoundingBox.min.z = min(worldBoundingBox.min.z, corners[i].z);

		worldBoundingBox.max.x = max(worldBoundingBox.max.x, corners[i].x);
		worldBoundingBox.max.y = max(worldBoundingBox.max.y, corners[i].y);
		worldBoundingBox.max.z = max(worldBoundingBox.max.z, corners[i].z);
	}

	
}

void Billboard::DrawMeshes(RootSignature* _rootSignature, PipelineState* _pipelineState, bool _customConstants)
{

	auto currentIndex = Engine::GetInstance()->CurrentBackBufferIndex(); // 現在のフレーム番号を取得する
	auto commandList = Engine::GetInstance()->CommandList(); // コマンドリスト
	auto vbView = vertexBuffer->GetView(); // 頂点バッファビュー

	commandList->SetGraphicsRootSignature(_rootSignature->Get()); // ルートシグネチャをセット
	commandList->SetPipelineState(ResolveShaderPipeline(_pipelineState)); // パイプラインステートをセット（カスタムシェーダーが有効ならそちら）
	commandList->SetDescriptorHeaps(1, DescriptorHeap::GetInstance()->GetHeap().GetAddressOf());

	commandList->SetGraphicsRootConstantBufferView(0, constBuffer[currentIndex]->GetAddress()); // 定数バッファをセット
	commandList->SetGraphicsRootDescriptorTable(1, descriptorHandle->handleGPU);
	if (_customConstants)
	{
		BindShaderConstants(commandList, currentIndex); // カスタムシェーダー用の b8
	}

	commandList->SetGraphicsRootConstantBufferView(3, billBoardCameraConstBuffer[currentIndex]->GetAddress()); // 定数バッファをセット

	commandList->IASetPrimitiveTopology(D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST);//適切な形に表示をするようにする
	
	UINT instanceCount = 1;
	if (instanceBatch)
	{
		
		// スロット0 : メッシュの頂点 / スロット1 : インスタンスごとのデータ(画面内のものだけ。影つきなら影用も含む)
		instanceBatch->BindMain(commandList, vbView, currentIndex);
		instanceCount = instanceBatch->GetMainDrawCount();
	}
	else
	{
		commandList->IASetVertexBuffers(0, 1, &vbView);
	}

	commandList->IASetIndexBuffer(&indexBuffer->View());

	commandList->DrawIndexedInstanced(6, instanceCount, 0, 0, 0); //形に応じたインデックスの数分描画する
}


void Billboard::SetRect(float _startX, float _startY, float _width, float _height)
{
	SetRect(Vector4(_startX, _startY, _width, _height));
}

void Billboard::SetRect(const Vector4& _rect)
{
	uvRect.x = _rect.x / textureSize.width;
	uvRect.y = _rect.y / textureSize.height;
	uvRect.z = _rect.z / textureSize.width;
	uvRect.w = _rect.w / textureSize.height;

	const Vector2 size = { _rect.z / 2.0f ,_rect.w / 2.0f };
	//if (!defalutSize) {
	//	return;
	//}
	vertices[0].position = { -size.x,  size.y, 0.0f };
	vertices[1].position = { size.x,  size.y, 0.0f };
	vertices[2].position = { size.x, -size.y, 0.0f };
	vertices[3].position = { -size.x, -size.y, 0.0f };

	vertexBuffer->BufferMapping(vertices.data());
}

void Billboard::SetRectUV(const Vector4& _rect)
{
	//uvの値を座標変換
	Vector4 rect = { _rect.x * textureSize.width,_rect.y * textureSize.height ,_rect.z * textureSize.width ,_rect.w * textureSize.height };
	SetRect(rect);
}

void Billboard::CalculateBoundingBox()
{
	UINT size = vertices.size();
	for (UINT i = 0; i < size; i++)
	{
		Vector3 pos = vertices[i].position;

		// 最小値
		boundingBox.min.x = min(boundingBox.min.x, pos.x);
		boundingBox.min.y = min(boundingBox.min.y, pos.y);
		boundingBox.min.z = min(boundingBox.min.z, pos.z);

		// 最大値
		boundingBox.max.x = max(boundingBox.max.x, pos.x);
		boundingBox.max.y = max(boundingBox.max.y, pos.y);
		boundingBox.max.z = max(boundingBox.max.z, pos.z);
	}
}


void Billboard::EnableInstancing(std::shared_ptr<InstanceBatch> _batch)
{
	instanceBatch = std::move(_batch);

	if (vertices.empty())
	{
		// Load の前。Load(Init)の中で、インスタンシング用のパイプラインとローカルAABBが設定される
		return;
	}

	if (instanceBatch)
	{
		instanceBatch->SetLocalBounds(boundingBox);
	}

	if (HasShader())
	{
		OutputDebugStringW(L"BillBoard::EnableInstancing: カスタムシェーダーは、EnableInstancing の後でもう一度 SetShader してください(入力レイアウトが変わるため)\n");
	}

	RebuildPipelinesForInstancing();
}

void Billboard::RebuildPipelinesForInstancing()
{
	// 入力レイアウトと頂点シェーダーを、今の状態(インスタンシングの有無)に合わせて作り直す
	SetPipelineState(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, DefaultVsPath(), "TexVsMain", L"Shader/FBXModelShader/FBXModelPixelShader.hlsl", "BasicPS_FBX");
}

const wchar_t* Billboard::DefaultVsPath() const
{
	return instanceBatch ? L"Shader/2DTextureShader/2DTextureInstancingVertexShader.hlsl" : L"Shader/2DTextureShader/2DTextureVertexShader.hlsl";
}

D3D12_INPUT_LAYOUT_DESC Billboard::CurrentInputLayout() const
{
	if (instanceBatch)
	{
		return InstanceBatch::MakeInputLayout(Vertex::InputLayout);
	}
	return Vertex::InputLayout;
}

bool Billboard::SetShader(std::shared_ptr<Shader> _shader)
{
	if (!ShaderSupport::SetShader(std::move(_shader)))
	{
		return false;
	}
	return true;
}


void Billboard::Update()
{
}

void Billboard::Draw()
{

	// カスタムシェーダーが登録済みで ON なら、描画モード（Standard / PBR）より優先する
	if (IsShaderEnabled())
	{
		DrawMeshes(rootSignature.get(), currentPipelineState.get(), true);;
		return;
	}

	DrawMeshes(rootSignature.get(), currentPipelineState.get());
}

void Billboard::SetBlendMode(BlendState _blendState)
{
	pipelineState->SetBlendMode(_blendState);
	yBillBoardPipelineState->SetBlendMode(_blendState);
	allBillBoardPipelineState->SetBlendMode(_blendState);
	blendState = _blendState;
	ApplyShaderBlendMode(_blendState);
}
