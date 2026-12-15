#include "AssimpLoader.h"
#include "../ShaderStruct/ShaderStruct.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <filesystem>
#include "../FBXModel/FBXModel.h"
#include "../ResultErrorHandle/ResultErrorHandle.h"
#include "../ModelSettings/ModelSettings.h"

namespace fs = std::filesystem;

std::wstring GetDirectoryPath(const std::wstring& origin)
{
    fs::path p = origin.c_str();
    return p.remove_filename().c_str();
}

std::string ToUTF8(const std::wstring& value)
{
    auto length = WideCharToMultiByte(CP_UTF8, 0U, value.data(), -1, nullptr, 0, nullptr, nullptr);
    auto buffer = new char[length];

    WideCharToMultiByte(CP_UTF8, 0U, value.data(), -1, buffer, length, nullptr, nullptr);

    std::string result(buffer);
    delete[] buffer;
    buffer = nullptr;

    return result;
}

static DirectX::XMFLOAT4X4 ConvertMatrix(const aiMatrix4x4& a)
{
    // Assimpの変換行列をDirectXの行ベクトル規約に変換
    return DirectX::XMFLOAT4X4(a.a1, a.b1, a.c1, a.d1, a.a2, a.b2, a.c2, a.d2, a.a3, a.b3, a.c3, a.d3, a.a4, a.b4, a.c4, a.d4);
}

static std::wstring ResolveTexturePath(const std::wstring& modelFile, const std::wstring& texPath)
{
    const fs::path modelPath(modelFile);
    const fs::path dir = modelPath.parent_path();
    const fs::path stem = modelPath.stem();

    // "/" と "\" のどちらの区切りでもファイル名だけ取り出す
    const size_t pos = texPath.find_last_of(L"/\\");
    const fs::path fn((pos == std::wstring::npos) ? texPath : texPath.substr(pos + 1));

    std::wstring rel = texPath;
    std::replace(rel.begin(), rel.end(), L'\\', L'/');

    //Step1 : 想定しているフォルダ構造で検索をする
    const fs::path candidates[] =
    {
        dir / fn,                                       // FBXと同じフォルダ
        dir / fs::path(rel),                            // FBXに書かれた相対パスそのまま
        dir / (stem.wstring() + L".fbm") / fn,          // <FBX名>.fbm フォルダ
        dir / L"textures" / fn,
        dir / L"Textures" / fn,
    };

    for (const auto& c : candidates)
    {
        std::error_code ec;
        if (fs::exists(c, ec))
            return c.wstring(); //検索項目の中にあればそのファイルパスを読み込む
    }

    //Step2 : FBXのフォルダ以下をファイル名で再帰検索
    std::error_code ec;
    for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec))
    {
        if (ec)
            break; //エラーが出たらブレイク
        if (it->is_regular_file(ec) && it->path().filename() == fn)
            return it->path().wstring(); //見つかれば
    }

    return L"404_NotFound_Texture_Path.err"; //最後まで探して見つからなければテクスチャが見つからない
}

// FBX(Assimp)から取れたパスはUTF-8なので、UTF-8として変換してから探す
static std::wstring ResolveTexturePath(const std::wstring& modelFile, const std::string& texPathUtf8)
{
    return ResolveTexturePath(modelFile, UTFConverter::Utf8ToWide(texPathUtf8));
}

// マテリアル名(JSON のキー)。定義はこのファイルの下のほうにある
static std::string GetMaterialName(const aiMaterial* mat, unsigned int index);

ResultErrorHandle::ErrorCode AssimpLoader::Load(const ImportSettings& setting, ModelData& _model)
{
    // パス確認
    ResultErrorHandle::ErrorCode pathResult = CheckPath(setting.filename);

    if (pathResult != ResultErrorHandle::ErrorCode::OK)
    {
        return pathResult;
    }

    _model.meshes.clear();
    _model.animations.clear();
    _model.bones.clear();
    _model.boneMap.clear();
    _model.nodes.clear();
    _model.rootNodeIndex = -1;
    _model.globalInverseTransform = Matrix::Identity();
    auto& meshes = _model.meshes;
    auto& animations = _model.animations;

    auto inverseU = setting.inverseU;
    auto inverseV = setting.inverseV;

    auto path = ToUTF8(setting.filename);

    Assimp::Importer importer;

    int flag = 0;

    flag |= aiProcess_Triangulate;
    //flag |= aiProcess_PreTransformVertices; //モーション付きのアニメーションを読み込むときに入らない
    flag |= aiProcess_CalcTangentSpace;
    flag |= aiProcess_GenSmoothNormals;
    flag |= aiProcess_GenUVCoords;
    flag |= aiProcess_RemoveRedundantMaterials;
    flag |= aiProcess_OptimizeMeshes;
    flag |= aiProcess_LimitBoneWeights;

    auto scene = importer.ReadFile(path, flag);

    // Assimpの解析失敗
    if (scene == nullptr)
    {
        OutputDebugStringA(importer.GetErrorString());
        return ResultErrorHandle::ErrorCode::ParseFailed;
    }

    meshes.clear();

    // モデルごとの設定ファイル(<モデル名>.fbx.json)を読み込む。無ければ、このロードの最後に自動で作る
    ModelSettings sidecar = ModelSettings::Load(setting.filename);
    bool settingsDirty = sidecar.dirty;

    meshes.resize(scene->mNumMeshes);
    for (size_t i = 0; i < meshes.size(); i++) {
        const auto pMesh = scene->mMeshes[i];
        if (pMesh == nullptr)
        {
            return ResultErrorHandle::ErrorCode::InvalidData;
        }

        LoadMesh(meshes[i], pMesh, inverseU, inverseV);
        LoadBones(meshes[i], pMesh, _model);

        const auto materialIndex = pMesh->mMaterialIndex;
        if (materialIndex < scene->mNumMaterials)
        {
            const auto pMaterial = scene->mMaterials[materialIndex];

            // JSON はマテリアル名で引く。初めてのマテリアルなら、あとで JSON に書き足す
            const std::string materialName = GetMaterialName(pMaterial, materialIndex);
            if (sidecar.materials.find(materialName) == sidecar.materials.end())
            {
                settingsDirty = true;
            }
            MaterialSettings& materialSettings = sidecar.materials[materialName];

            LoadDiffuseTexture(setting.filename, meshes[i], pMaterial, materialSettings, settingsDirty);
            LoadNormalTexture(setting.filename, meshes[i], pMaterial, materialSettings, settingsDirty);
            LoadHeightTexture(setting.filename, meshes[i], pMaterial, materialSettings, settingsDirty);
            LoadMetallicTexture(setting.filename, meshes[i], pMaterial, materialSettings, settingsDirty);
            LoadRoughnessTexture(setting.filename, meshes[i], pMaterial, materialSettings, settingsDirty);
            LoadAOTexture(setting.filename, meshes[i], pMaterial, materialSettings, settingsDirty);

        }
    }

    //アニメーション読み込み
    animations.clear();

    DirectX::XMFLOAT4X4 rootTransform = ConvertMatrix(scene->mRootNode->mTransformation);
    Matrix rootMatrix = DirectX::XMLoadFloat4x4(&rootTransform);;

    // ルートノードの逆行列を保存
    _model.globalInverseTransform = rootMatrix.Inverse();

    _model.rootNodeIndex = LoadNodeHierarchy(scene->mRootNode, -1, _model);

    // ボーン名 → ノード番号。メッシュを持たないノードを優先する
    std::unordered_map<std::wstring, int> nodeByName;
    for (size_t n = 0; n < _model.nodes.size(); ++n) {
        if (_model.nodes[n].meshIndices.empty()) {
            nodeByName.emplace(_model.nodes[n].name, static_cast<int>(n));
        }
    }

    for (size_t n = 0; n < _model.nodes.size(); ++n)
    {
        nodeByName.emplace(_model.nodes[n].name, static_cast<int>(n)); // 既にあれば上書きされない
    }

    for (auto& bone : _model.bones)
    {
        auto it = nodeByName.find(bone.name);
        bone.nodeIndex = (it != nodeByName.end()) ? it->second : -1;
    }

    if (scene->mNumAnimations > 0)
    {
        if (LoadAnimations(scene, animations) != ResultErrorHandle::ErrorCode::OK)
        {
            return ResultErrorHandle::ErrorCode::InvalidData;
        }

    }

    ApplyStaticMeshNodeTransforms(_model);

    // 設定ファイルが無い(または足りない項目がある)ときは書き出す。壊れている JSON は上書きしない
    if (sidecar.state == ModelSettings::State::New || settingsDirty)
    {
        sidecar.Save();
    }
    _model.settings = sidecar;

    scene = nullptr;

    return ResultErrorHandle::ErrorCode::OK;
}

ResultErrorHandle::ErrorCode AssimpLoader::LoadAnimation(const std::string& _filePath, ModelData& _model)
{
    return LoadAnimation(GetWideString(_filePath), _model);
}

ResultErrorHandle::ErrorCode AssimpLoader::LoadAnimation(const std::wstring& _filePath, ModelData& _model)
{
    Assimp::Importer importer;

    // キャラ側の設定と同じにする（キャラ側で何も設定していないなら、ここも不要）
    // importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);

    auto path = ToUTF8(_filePath);

    const aiScene* scene = importer.ReadFile(path, 0);   // フラグは0

    if (scene == nullptr)
    {
        OutputDebugStringA(importer.GetErrorString());
        return ResultErrorHandle::ErrorCode::ParseFailed;
    }

    if (scene->mNumAnimations == 0)
    {
        OutputDebugStringA("このファイルにはアニメーションがありません\n");
        return ResultErrorHandle::ErrorCode::InvalidData;
    }

    return LoadAnimations(scene, _model.animations);
}

void AssimpLoader::LoadMesh(Mesh& dst, const aiMesh* src, bool inverseU, bool inverseV)
{
    aiVector3D zero3D(0.0f, 0.0f, 0.0f);
    aiColor4D zeroColor(1.0f, 1.0f, 1.0f, 1.0f);

    dst.Vertices.resize(src->mNumVertices);

    for (auto i = 0u; i < src->mNumVertices; ++i)
    {
        auto position = &(src->mVertices[i]);
        auto normal = src->HasNormals() ? &src->mNormals[i] : &zero3D;
        auto uv = (src->HasTextureCoords(0)) ? &(src->mTextureCoords[0][i]) : &zero3D;

        auto color = (src->HasVertexColors(0)) ? &(src->mColors[0][i]) : &zeroColor;

        // 接線（Tangent）の取得とゼロチェック
        aiVector3D validTangent(1.0f, 0.0f, 0.0f);
        bool hasValidTangent = false;

        if (src->HasTangentsAndBitangents())
        {
            aiVector3D t = src->mTangents[i];
            // 長さの2乗が 0.0001f より大きければ有効な接線とみなす
            if ((t.x * t.x + t.y * t.y + t.z * t.z) > 0.0001f)
            {
                validTangent = t;
                hasValidTangent = true;
            }
        }

        // 接線が無効（または無い）場合は、法線と平行にならない軸から外積で安全に作る
        if (!hasValidTangent)
        {
            aiVector3D n = *normal;
            // 法線がほぼX軸(1,0,0)を向いている場合はZ軸(0,0,1)を基準にする
            aiVector3D up = (std::abs(n.x) > 0.9f) ? aiVector3D(0.0f, 0.0f, 1.0f) : aiVector3D(1.0f, 0.0f, 0.0f);

            // 外積 (up × n) で法線に直交する接線を作る
            validTangent = aiVector3D(
                up.y * n.z - up.z * n.y,
                up.z * n.x - up.x * n.z,
                up.x * n.y - up.y * n.x
            );
            validTangent.Normalize();
        }

        // 従法線（Bitangent）の向き（+1.0f または -1.0f）を計算
        float tangentW = 1.0f;
        if (src->HasNormals() && hasValidTangent)
        {
            auto bitangent = &(src->mBitangents[i]);
            aiVector3D crossNT(
                normal->y * validTangent.z - normal->z * validTangent.y,
                normal->z * validTangent.x - normal->x * validTangent.z,
                normal->x * validTangent.y - normal->y * validTangent.x
            );
            float dot = crossNT.x * bitangent->x + crossNT.y * bitangent->y + crossNT.z * bitangent->z;
            tangentW = (dot < 0.0f) ? -1.0f : 1.0f;
        }

        //反転オプションが合ったらUVを反転させる
        if (inverseU) {
            uv->x = 1 - uv->x;
        }

        if (inverseV) {
            uv->y = 1 - uv->y;
        }

        VertexSkinning3D vertex = {};
        vertex.position = Vector3(position->x, position->y, position->z);
        vertex.normal = Vector3(normal->x, normal->y, normal->z);
        vertex.uv = Vector2(uv->x, uv->y);
        vertex.tangent = Vector4(validTangent.x, validTangent.y, validTangent.z, tangentW);
        vertex.color = Vector4(color->r, color->g, color->b, color->a);

        dst.Vertices[i] = vertex;
    }


    dst.Indices.resize(src->mNumFaces * 3);

    for (auto i = 0u; i < src->mNumFaces; ++i)
    {
        const auto& face = src->mFaces[i];

        dst.Indices[i * 3 + 0] = face.mIndices[0];
        dst.Indices[i * 3 + 1] = face.mIndices[1];
        dst.Indices[i * 3 + 2] = face.mIndices[2];
    }
}

// 指定した種類のテクスチャを優先順に探し、最初に見つかったパスを返す
// (Blender は DIFFUSE / NORMALS、Maya の PBS 系マテリアルは BASE_COLOR / NORMAL_CAMERA、
//  Maya の bump2d 経由の法線マップは HEIGHT に入ることがある)
static bool GetTexturePathWithFallback(const aiMaterial* mat, std::initializer_list<aiTextureType> types, aiString& outPath)
{
    for (const aiTextureType type : types)
    {
        if (mat->GetTextureCount(type) > 0 && mat->GetTexture(type, 0, &outPath) == AI_SUCCESS)
        {
            return true;
        }
    }
    return false;
}

// マテリアル名(JSON のキーに使う)。名前が付いていないときは番号で代用する
static std::string GetMaterialName(const aiMaterial* mat, unsigned int index)
{
    aiString name;
    if (mat->Get(AI_MATKEY_NAME, name) == AI_SUCCESS && name.length > 0)
    {
        return name.C_Str();
    }
    return "material_" + std::to_string(index);
}

// "C:\\a\\b\\tex.png" や "a/b/tex.png" から、ファイル名だけを取り出す
static std::string FileNameOf(const std::string& path)
{
    const size_t pos = path.find_last_of("/\\");
    return (pos == std::string::npos) ? path : path.substr(pos + 1);
}

// 見つけたテクスチャを「モデルのフォルダからの相対パス」にして、JSON に残せる形(UTF-8)にする
static std::string ToSidecarTexturePath(const std::wstring& modelFile, const std::wstring& resolved)
{
    fs::path rel = fs::path(resolved).lexically_relative(fs::path(modelFile).parent_path());
    if (rel.empty())
    {
        rel = fs::path(resolved); // 別のドライブなど、相対にできないときはそのまま
    }
    return UTFConverter::wstring_to_utf8(rel.generic_wstring());
}

void AssimpLoader::LoadDiffuseTexture(const wchar_t* filename, Mesh& dst, const aiMaterial* src, MaterialSettings& material, bool& settingsDirty)
{
    // JSON にテクスチャ名が書かれていれば、FBX の情報より優先する
    if (!material.diffuse.empty())
    {
        const std::wstring jsonName = UTFConverter::Utf8ToWide(material.diffuse);
        dst.DiffuseMap = ResolveTexturePath(filename, jsonName);

        if (dst.DiffuseMap == L"404_NotFound_Texture_Path.err") {
            textureLoader = false;
            OutputDebugStringW((L"[Texture] JSONで指定されたテクスチャが見つかりません: " + jsonName + L"\n").c_str());
        }
        else {
            textureLoader = true;
            OutputDebugStringW((L"[Texture] JSONの指定で読み込み: " + dst.DiffuseMap + L"\n").c_str());
        }
        return;
    }

    aiString path;

    if (GetTexturePathWithFallback(src, { aiTextureType_DIFFUSE, aiTextureType_BASE_COLOR }, path))
    {
        const std::string p = path.C_Str();

        // 埋め込みテクスチャ("*0" など)は未対応
        if (!p.empty() && p[0] == '*')
        {
            OutputDebugStringA("[Texture] 埋め込みテクスチャ(未対応)\n");
            dst.DiffuseMap.clear();
            return;
        }

        dst.DiffuseMap = ResolveTexturePath(filename, p);

        // FBX から見つけた結果を JSON に残す(次回からは JSON の内容が使われる)
        material.diffuse = (dst.DiffuseMap == L"404_NotFound_Texture_Path.err") ? FileNameOf(p) : ToSidecarTexturePath(filename, dst.DiffuseMap);
        settingsDirty = true;

        if (dst.DiffuseMap == L"404_NotFound_Texture_Path.err") {
            textureLoader = false;
        }
        else {
            textureLoader = true;
        }

        if (dst.DiffuseMap.empty())
            OutputDebugStringA(("[Texture] 見つかりません: " + p + "\n").c_str());
        else
            OutputDebugStringW((L"[Texture] 読み込み: " + dst.DiffuseMap + L"\n").c_str());
    }
    else
    {
        dst.DiffuseMap.clear();
        dst.DiffuseMap = L"NO_DIFFUSE_IMAGE.err";
        textureLoader = false;
    }
    //テクスチャが設定されていないものはエラーマテリアルにはならないようにする
    if (path.Empty()) {
        textureLoader = true;;
    }
}

void AssimpLoader::LoadNormalTexture(const wchar_t* filename, Mesh& dst, const aiMaterial* src, MaterialSettings& material, bool& settingsDirty)
{
    // JSON にテクスチャ名が書かれていれば、FBX の情報より優先する
    if (!material.normal.empty())
    {
        const std::wstring jsonName = UTFConverter::Utf8ToWide(material.normal);
        dst.NormalMap = ResolveTexturePath(filename, jsonName);

        if (dst.NormalMap == L"404_NotFound_Texture_Path.err")
            OutputDebugStringW((L"[NormalTexture] JSONで指定されたテクスチャが見つかりません: " + jsonName + L"\n").c_str());
        else
            OutputDebugStringW((L"[NormalTexture] JSONの指定で読み込み: " + dst.NormalMap + L"\n").c_str());
        return;
    }

    aiString path;

    if (GetTexturePathWithFallback(src, { aiTextureType_NORMALS, aiTextureType_NORMAL_CAMERA, aiTextureType_HEIGHT }, path))
    {
        const std::string p = path.C_Str();

        // 埋め込みテクスチャ("*0" など)は未対応
        if (!p.empty() && p[0] == '*')
        {
            OutputDebugStringA("[NormalTexture] 埋め込みテクスチャ(未対応)\n");
            dst.NormalMap.clear();
            return;
        }

        dst.NormalMap = ResolveTexturePath(filename, p);

        // FBX から見つけた結果を JSON に残す(次回からは JSON の内容が使われる)
        material.normal = (dst.NormalMap == L"404_NotFound_Texture_Path.err") ? FileNameOf(p) : ToSidecarTexturePath(filename, dst.NormalMap);
        settingsDirty = true;

        if (dst.NormalMap.empty())
            OutputDebugStringA(("[NormalTexture] 見つかりません: " + p + "\n").c_str());
        else
            OutputDebugStringW((L"[NormalTexture] 読み込み: " + dst.NormalMap + L"\n").c_str());
    }
    else
    {
        dst.NormalMap.clear();
        dst.NormalMap = L"NO_NORMAL_IMAGE.err";
    }
}

void AssimpLoader::LoadHeightTexture(const wchar_t* filename, Mesh& dst, const aiMaterial* src, MaterialSettings& material, bool& settingsDirty)
{
    // JSON にテクスチャ名が書かれていれば、FBX の情報より優先する
    if (!material.height.empty())
    {
        const std::wstring jsonName = UTFConverter::Utf8ToWide(material.height);
        dst.HeightMap = ResolveTexturePath(filename, jsonName);

        if (dst.HeightMap == L"404_NotFound_Texture_Path.err")
            OutputDebugStringW((L"[HeightTexture] JSONで指定されたテクスチャが見つかりません: " + jsonName + L"\n").c_str());
        else
            OutputDebugStringW((L"[HeightTexture] JSONの指定で読み込み: " + dst.HeightMap + L"\n").c_str());
        return;
    }

    aiString path;

    if (GetTexturePathWithFallback(src, { aiTextureType_HEIGHT, aiTextureType_DISPLACEMENT }, path))
    {
        const std::string p = path.C_Str();

        // 埋め込みテクスチャ("*0" など)は未対応
        if (!p.empty() && p[0] == '*')
        {
            OutputDebugStringA("[HeightTexture] 埋め込みテクスチャ(未対応)\n");
            dst.HeightMap.clear();
            return;
        }

        dst.HeightMap = ResolveTexturePath(filename, p);

        // FBX から見つけた結果を JSON に残す(次回からは JSON の内容が使われる)
        material.height = (dst.HeightMap == L"404_NotFound_Texture_Path.err") ? FileNameOf(p) : ToSidecarTexturePath(filename, dst.HeightMap);
        settingsDirty = true;

        if (dst.HeightMap.empty())
            OutputDebugStringA(("[HeightTexture] 見つかりません: " + p + "\n").c_str());
        else
            OutputDebugStringW((L"[HeightTexture] 読み込み: " + dst.HeightMap + L"\n").c_str());
    }
    else
    {
        dst.HeightMap.clear();
        dst.HeightMap = L"NO_HEIGHT_IMAGE.err";
    }
}

void AssimpLoader::LoadMetallicTexture(const wchar_t* filename, Mesh& dst, const aiMaterial* src, MaterialSettings& material, bool& settingsDirty)
{
    // JSON にテクスチャ名が書かれていれば、FBX の情報より優先する
    if (!material.metallic.empty())
    {
        const std::wstring jsonName = UTFConverter::Utf8ToWide(material.metallic);
        dst.MetallicMap = ResolveTexturePath(filename, jsonName);

        if (dst.MetallicMap == L"404_NotFound_Texture_Path.err")
            OutputDebugStringW((L"[HeightTexture] JSONで指定されたテクスチャが見つかりません: " + jsonName + L"\n").c_str());
        else
            OutputDebugStringW((L"[HeightTexture] JSONの指定で読み込み: " + dst.MetallicMap + L"\n").c_str());
        return;
    }

    aiString path;

    if (GetTexturePathWithFallback(src, { aiTextureType_METALNESS }, path))
    {
        const std::string p = path.C_Str();

        // 埋め込みテクスチャ("*0" など)は未対応
        if (!p.empty() && p[0] == '*')
        {
            OutputDebugStringA("[HeightTexture] 埋め込みテクスチャ(未対応)\n");
            dst.MetallicMap.clear();
            return;
        }

        dst.MetallicMap = ResolveTexturePath(filename, p);

        // FBX から見つけた結果を JSON に残す(次回からは JSON の内容が使われる)
        material.metallic = (dst.MetallicMap == L"404_NotFound_Texture_Path.err") ? FileNameOf(p) : ToSidecarTexturePath(filename, dst.MetallicMap);
        settingsDirty = true;

        if (dst.MetallicMap.empty())
            OutputDebugStringA(("[HeightTexture] 見つかりません: " + p + "\n").c_str());
        else
            OutputDebugStringW((L"[HeightTexture] 読み込み: " + dst.MetallicMap + L"\n").c_str());
    }
    else
    {
        dst.MetallicMap.clear();
        dst.MetallicMap = L"NO_MetallicMap_IMAGE.err";
    }
}

void AssimpLoader::LoadRoughnessTexture(const wchar_t* filename, Mesh& dst, const aiMaterial* src, MaterialSettings& material, bool& settingsDirty)
{
    // JSON にテクスチャ名が書かれていれば、FBX の情報より優先する
    if (!material.roughness.empty())
    {
        const std::wstring jsonName = UTFConverter::Utf8ToWide(material.roughness);
        dst.RoughnessMap = ResolveTexturePath(filename, jsonName);

        if (dst.HeightMap == L"404_NotFound_Texture_Path.err")
            OutputDebugStringW((L"[HeightTexture] JSONで指定されたテクスチャが見つかりません: " + jsonName + L"\n").c_str());
        else
            OutputDebugStringW((L"[HeightTexture] JSONの指定で読み込み: " + dst.RoughnessMap + L"\n").c_str());
        return;
    }

    aiString path;

    if (GetTexturePathWithFallback(src, { aiTextureType_MAYA_SPECULAR_ROUGHNESS, aiTextureType_DIFFUSE_ROUGHNESS }, path))
    {
        const std::string p = path.C_Str();

        // 埋め込みテクスチャ("*0" など)は未対応
        if (!p.empty() && p[0] == '*')
        {
            OutputDebugStringA("[HeightTexture] 埋め込みテクスチャ(未対応)\n");
            dst.RoughnessMap.clear();
            return;
        }

        dst.RoughnessMap = ResolveTexturePath(filename, p);

        // FBX から見つけた結果を JSON に残す(次回からは JSON の内容が使われる)
        material.roughness = (dst.RoughnessMap == L"404_NotFound_Texture_Path.err") ? FileNameOf(p) : ToSidecarTexturePath(filename, dst.RoughnessMap);
        settingsDirty = true;

        if (dst.RoughnessMap.empty())
            OutputDebugStringA(("[HeightTexture] 見つかりません: " + p + "\n").c_str());
        else
            OutputDebugStringW((L"[HeightTexture] 読み込み: " + dst.RoughnessMap + L"\n").c_str());
    }
    else
    {
        dst.RoughnessMap.clear();
        dst.RoughnessMap = L"NO_RoughnessMap_IMAGE.err";
    }
}

void AssimpLoader::LoadAOTexture(const wchar_t* filename, Mesh& dst, const aiMaterial* src, MaterialSettings& material, bool& settingsDirty)
{
    // JSON にテクスチャ名が書かれていれば、FBX の情報より優先する
    if (!material.ao.empty())
    {
        const std::wstring jsonName = UTFConverter::Utf8ToWide(material.ao);
        dst.AoMap = ResolveTexturePath(filename, jsonName);

        if (dst.AoMap == L"404_NotFound_Texture_Path.err")
            OutputDebugStringW((L"[HeightTexture] JSONで指定されたテクスチャが見つかりません: " + jsonName + L"\n").c_str());
        else
            OutputDebugStringW((L"[HeightTexture] JSONの指定で読み込み: " + dst.AoMap + L"\n").c_str());
        return;
    }

    aiString path;

    if (GetTexturePathWithFallback(src, { aiTextureType_AMBIENT_OCCLUSION,aiTextureType_LIGHTMAP,aiTextureType_AMBIENT }, path))
    {
        const std::string p = path.C_Str();

        // 埋め込みテクスチャ("*0" など)は未対応
        if (!p.empty() && p[0] == '*')
        {
            OutputDebugStringA("[HeightTexture] 埋め込みテクスチャ(未対応)\n");
            dst.HeightMap.clear();
            return;
        }

        dst.AoMap = ResolveTexturePath(filename, p);

        // FBX から見つけた結果を JSON に残す(次回からは JSON の内容が使われる)
        material.ao = (dst.AoMap == L"404_NotFound_Texture_Path.err") ? FileNameOf(p) : ToSidecarTexturePath(filename, dst.AoMap);
        settingsDirty = true;

        if (dst.AoMap.empty())
            OutputDebugStringA(("[HeightTexture] 見つかりません: " + p + "\n").c_str());
        else
            OutputDebugStringW((L"[HeightTexture] 読み込み: " + dst.AoMap + L"\n").c_str());
    }
    else
    {
        dst.AoMap.clear();
        dst.AoMap = L"NO_AoMap_IMAGE.err";
    }
}

ResultErrorHandle::ErrorCode AssimpLoader::LoadAnimations(const aiScene* scene, std::vector<AnimationData>& animations)
{
    if (scene == nullptr)
    {
        return ResultErrorHandle::ErrorCode::ParseFailed;
    }

    if (scene->mNumAnimations == 0)
    {
        return ResultErrorHandle::ErrorCode::InvalidData;
    }

    if (scene->mNumAnimations == 0)
    {
        OutputDebugStringA("FBXファイルにアニメーションがありません。\n");
        return ResultErrorHandle::ErrorCode::InvalidData;
    }

    //呼び出し側が「新しく入ったもの」を特定できるようにする
    const size_t firstIndex = animations.size();

    animations.reserve(animations.size() + scene->mNumAnimations);

    // ファイル内の全アニメーションを読み込む
    for (uint32_t i = 0; i < scene->mNumAnimations; ++i)
    {
        const aiAnimation* srcAnimation = scene->mAnimations[i];

        AnimationData dstAnimation{};

        // アニメーション名
        dstAnimation.name = GetWideString(srcAnimation->mName.C_Str());

        // 名前が空の場合は仮の名前を設定
        if (dstAnimation.name.empty())
        {
            dstAnimation.name = L"Animation_" + std::to_wstring(i);
        }

        // 再生時間（tick単位）
        dstAnimation.duration = srcAnimation->mDuration;

        // 1秒あたりのtick数
        dstAnimation.ticksPerSecond = srcAnimation->mTicksPerSecond;

        dstAnimation.channels.reserve(srcAnimation->mNumChannels);

        // 各ノードのアニメーションを読み込む
        for (uint32_t j = 0; j < srcAnimation->mNumChannels; ++j)
        {
            const aiNodeAnim* srcChannel = srcAnimation->mChannels[j];

            BoneChannel dstChannel{};

            // アニメーション対象のノード名
            dstChannel.nodeName = GetWideString(srcChannel->mNodeName.C_Str());

            //位置キーフレーム
            dstChannel.positionKeys.reserve(srcChannel->mNumPositionKeys);

            for (uint32_t k = 0; k < srcChannel->mNumPositionKeys; ++k)
            {
                const aiVectorKey& key = srcChannel->mPositionKeys[k];

                Vector3 position(key.mValue.x, key.mValue.y, key.mValue.z);

                dstChannel.positionKeys.emplace_back(key.mTime, position);
            }

            // 回転キーフレーム
            // クォータニオン
            dstChannel.rotationKeys.reserve(srcChannel->mNumRotationKeys);

            for (uint32_t k = 0; k < srcChannel->mNumRotationKeys; ++k)
            {
                const aiQuatKey& key = srcChannel->mRotationKeys[k];

                // Vector4の格納順序は x, y, z, w
                Vector4 rotation(key.mValue.x, key.mValue.y, key.mValue.z, key.mValue.w);

                dstChannel.rotationKeys.emplace_back(key.mTime, rotation);
            }

            // --------------------------------
            // スケールキーフレーム
            // --------------------------------
            dstChannel.scalingKeys.reserve(srcChannel->mNumScalingKeys);

            for (uint32_t k = 0; k < srcChannel->mNumScalingKeys; ++k)
            {
                const aiVectorKey& key = srcChannel->mScalingKeys[k];

                Vector3 scale(key.mValue.x, key.mValue.y, key.mValue.z);

                dstChannel.scalingKeys.emplace_back(key.mTime, scale);
            }

            dstAnimation.channels.emplace_back(std::move(dstChannel));
        }

        animations.emplace_back(std::move(dstAnimation));
    }

    return ResultErrorHandle::ErrorCode::OK;
}

ResultErrorHandle::ErrorCode AssimpLoader::LoadBones(Mesh& dst, const aiMesh* src, ModelData& model)
{
    for (uint32_t i = 0; i < src->mNumBones; ++i)
    {
        const aiBone* srcBone = src->mBones[i];
        dst.hasBones = true;

        // メッシュごとに別スロットを作る(共有しない)
        const uint32_t boneId = static_cast<uint32_t>(model.bones.size());

        BoneInfo info{};
        info.id = static_cast<int>(boneId);
        info.name = GetWideString(srcBone->mName.C_Str());
        info.offsetMatrix = ConvertMatrix(srcBone->mOffsetMatrix);
        model.bones.push_back(info);

        for (uint32_t j = 0; j < srcBone->mNumWeights; ++j)
        {
            const aiVertexWeight& w = srcBone->mWeights[j];
            if (w.mVertexId >= dst.Vertices.size())
                continue;
            dst.Vertices[w.mVertexId].AddBoneData(boneId, w.mWeight);
        }
    }

    // ウェイトを正規化
    for (auto& vertex : dst.Vertices)
    {
        float total = 0.0f;

        for (float weight : vertex.weights)
        {
            total += weight;
        }

        if (total > 0.0f)
        {
            for (float& weight : vertex.weights)
            {
                weight /= total;
            }
        }
    }
    return ResultErrorHandle::ErrorCode::OK;
}

int AssimpLoader::LoadNodeHierarchy(const aiNode* src, int parentIndex, ModelData& model)
{
    const int currentIndex = static_cast<int>(model.nodes.size());

    NodeData node{};
    node.name = GetWideString(src->mName.C_Str());
    node.parentIndex = parentIndex;
    node.localTransform = ConvertMatrix(src->mTransformation);

    // ノードが持つメッシュのインデックスを保存
    for (unsigned int i = 0; i < src->mNumMeshes; ++i)
    {
        node.meshIndices.emplace_back(src->mMeshes[i]);
    }

    model.nodes.emplace_back(std::move(node));

    for (unsigned int i = 0; i < src->mNumChildren; ++i)
    {
        const int childIndex = LoadNodeHierarchy(src->mChildren[i], currentIndex, model);

        model.nodes[currentIndex].children.emplace_back(static_cast<uint32_t>(childIndex));
    }

    return currentIndex;
}

void AssimpLoader::ApplyStaticMeshNodeTransforms(ModelData& model)
{
    if (model.rootNodeIndex < 0 || model.rootNodeIndex >= static_cast<int>(model.nodes.size()))
    {
        return;
    }

    const size_t meshCount = model.meshes.size();

    // ノードのグローバル変換を計算する
    std::vector<DirectX::XMMATRIX> globalTransforms(model.nodes.size(), DirectX::XMMatrixIdentity());

    auto calculateGlobal = [&](auto&& self, int nodeIndex, DirectX::FXMMATRIX parentTransform) -> void
        {
            const NodeData& node = model.nodes[nodeIndex];

            const DirectX::XMMATRIX local = DirectX::XMLoadFloat4x4(&node.localTransform);

            // 行ベクトル方式：ローカル * 親
            globalTransforms[nodeIndex] = local * parentTransform;

            for (uint32_t childIndex : node.children)
            {
                if (childIndex < model.nodes.size())
                {
                    self(self, static_cast<int>(childIndex), globalTransforms[nodeIndex]);
                }
            }
        };

    calculateGlobal(calculateGlobal, model.rootNodeIndex, DirectX::XMMatrixIdentity());

    // 同じメッシュを複数のノードが使う場合があるので、ノードごとに複製して焼き込む
    std::vector<Mesh> result;
    std::vector<bool> used(meshCount, false);
    std::vector<int> skinnedIndices(meshCount, -1);

    for (size_t nodeIndex = 0; nodeIndex < model.nodes.size(); ++nodeIndex)
    {
        for (uint32_t& meshIndex : model.nodes[nodeIndex].meshIndices)
        {
            if (meshIndex >= meshCount)
                continue;

            used[meshIndex] = true;
            const Mesh& source = model.meshes[meshIndex];

            // ボーンを持つメッシュは、今まで通り1つだけ残して焼き込まない
            if (source.hasBones)
            {
                if (skinnedIndices[meshIndex] < 0)
                {
                    skinnedIndices[meshIndex] = static_cast<int>(result.size());
                    result.push_back(source);
                }
                meshIndex = static_cast<uint32_t>(skinnedIndices[meshIndex]);
                continue;
            }

            Mesh mesh = source; // 複製してから変換する

            const DirectX::XMMATRIX nodeWorld = globalTransforms[nodeIndex];

            // 法線用の逆転置行列
            const DirectX::XMMATRIX normalMatrix = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(nullptr, nodeWorld));

            for (auto& vertex : mesh.Vertices)
            {
                // position / normal / tangent は実際のメンバー名に合わせる
                DirectX::XMVECTOR position = DirectX::XMLoadFloat3(&vertex.position);

                position = DirectX::XMVector3TransformCoord(position, nodeWorld);

                DirectX::XMStoreFloat3(&vertex.position, position);

                DirectX::XMVECTOR normal = DirectX::XMLoadFloat3(&vertex.normal);

                normal = DirectX::XMVector3TransformNormal(normal, normalMatrix);

                normal = DirectX::XMVector3Normalize(normal);

                DirectX::XMStoreFloat3(&vertex.normal, normal);

                DirectX::XMVECTOR tangent = DirectX::XMLoadFloat4(&vertex.tangent);
                const float tangentW = vertex.tangent.w;                    // 元の符号を退避

                tangent = DirectX::XMVector3TransformNormal(tangent, nodeWorld);
                tangent = DirectX::XMVector3Normalize(tangent);

                DirectX::XMFLOAT3 t3;
                DirectX::XMStoreFloat3(&t3, tangent);
                vertex.tangent = Vector4(t3.x, t3.y, t3.z, tangentW);       // w を復元
            }

            // 反転（マイナスの拡大）されたノードは、三角形の向きも戻す
            if (DirectX::XMVectorGetX(DirectX::XMMatrixDeterminant(nodeWorld)) < 0.0f)
            {
                for (size_t k = 0; k + 2 < mesh.Indices.size(); k += 3)
                {
                    std::swap(mesh.Indices[k + 1], mesh.Indices[k + 2]);
                }
            }

            meshIndex = static_cast<uint32_t>(result.size());
            result.push_back(std::move(mesh));
        }
    }

    // どのノードからも使われていないメッシュは、そのまま残す
    for (size_t i = 0; i < meshCount; ++i)
    {
        if (!used[i])
            result.push_back(model.meshes[i]);
    }

    model.meshes = std::move(result);
}
