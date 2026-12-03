#pragma once

void DeleteNpcs();
void OpenNpc(int Type);
void DeleteMonsters();
void OpenMonsterModel(EMonsterModelType Type);

void OpenModel(int Type, wchar_t* Dir, wchar_t* ModelFileName, ...);
void OpenBasicData(HDC hDC);

// Eminence: montarias novas. Um Fenrir com nivel 1 a 7 usa a montaria daquele numero.
inline bool IsEminenceMountModel(int t) { return t >= MODEL_EMINENCE_MOUNT1 && t <= MODEL_EMINENCE_MOUNT7; }
inline bool IsFenrirMountModel(int t)
{
    return (t >= MODEL_FENRIR_BLACK && t <= MODEL_FENRIR_GOLD) || IsEminenceMountModel(t);
}
int EminenceMountModel(int fenrirModel, int skin);
void ReleaseMainData();
bool OpenFont();
void OpenLogoSceneData();
void ReleaseLogoSceneData();
void OpenCharacterSceneData();
void ReleaseCharacterSceneData();

void OpenPlayerTextures();
void OpenItemTextures();
// The textures of the item effects and the looks in code, at their BITMAP_ indices (OpenItemTextures loads them).
void OpenItemEffectTextures();
// Makes mesh 2 of the Grand Soul pants' model the grid their cloth moves
// (OpenItems once the item models are open; the item editor again after their
// slot took other data).
void PrepareGrandSoulPantsClothMesh();

void SaveOptions();
void SaveMacro(const wchar_t* FileName);
void OpenMacro(const wchar_t* FileName);

extern wchar_t AbuseFilter[][20];
extern wchar_t AbuseNameFilter[][20];
extern int AbuseFilterNumber;
extern int AbuseNameFilterNumber;