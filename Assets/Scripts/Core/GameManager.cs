using System.Collections;
using UnityEngine;
using TMPro;

public class GameManager : MonoBehaviour
{
    public static GameManager Instance { get; private set; }
    [Header("Prototype")]
    public Enemy enemyPrefab;
    public Transform[] pathPoints;
    public int startingCash = 650;
    public int startingLives = 100;
    public int enemiesPerWave = 8;
    public float spawnInterval = 1.2f;
    public float timeBetweenWaves = 5f;
    public TMP_Text cashText;
    public TMP_Text livesText;
    public TMP_Text waveText;

    public int Cash { get; private set; }
    public int Lives { get; private set; }
    public int Wave { get; private set; }
    private bool spawning;

    void Awake()
    {
        if (Instance != null && Instance != this) { Destroy(gameObject); return; }
        Instance = this;
        Cash = startingCash;
        Lives = startingLives;
        RefreshUI();
    }

    void Start() { StartCoroutine(WaveLoop()); }

    IEnumerator WaveLoop()
    {
        while (Lives > 0)
        {
            yield return new WaitForSeconds(timeBetweenWaves);
            Wave++;
            RefreshUI();
            spawning = true;
            int count = enemiesPerWave + (Wave - 1) * 2;
            for (int i = 0; i < count; i++)
            {
                if (enemyPrefab && pathPoints != null && pathPoints.Length > 1)
                {
                    Enemy enemy = Instantiate(enemyPrefab, pathPoints[0].position, Quaternion.identity);
                    enemy.SetPath(pathPoints);
                    enemy.SetHealth(1 + (Wave - 1) * 0.15f);
                }
                yield return new WaitForSeconds(spawnInterval);
            }
            spawning = false;
            while (FindObjectsOfType<Enemy>().Length > 0 && Lives > 0) yield return new WaitForSeconds(0.5f);
        }
    }

    public bool Spend(int amount)
    {
        if (Cash < amount) return false;
        Cash -= amount; RefreshUI(); return true;
    }
    public void Earn(int amount) { Cash += amount; RefreshUI(); }
    public void LoseLife(int amount = 1) { Lives = Mathf.Max(0, Lives - amount); RefreshUI(); }
    public void RefreshUI()
    {
        if (cashText) cashText.text = "$" + Cash;
        if (livesText) livesText.text = "Lives: " + Lives;
        if (waveText) waveText.text = "Wave: " + Wave;
    }
}