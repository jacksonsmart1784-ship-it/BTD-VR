using UnityEngine;

public class TowerPlacement : MonoBehaviour
{
    public Tower towerPrefab;
    public Camera playerCamera;
    public LayerMask groundMask = ~0;
    public int towerCost = 150;

    void Update()
    {
        // Desktop mouse / touch prototype input. VR controller ray input will be added next.
        if (!Input.GetMouseButtonDown(0)) return;
        if (!playerCamera) playerCamera = Camera.main;
        if (!playerCamera || !towerPrefab) return;
        Ray ray = playerCamera.ScreenPointToRay(Input.mousePosition);
        if (Physics.Raycast(ray, out RaycastHit hit, 100f, groundMask))
        {
            if (GameManager.Instance && GameManager.Instance.Spend(towerCost))
                Instantiate(towerPrefab, hit.point, Quaternion.identity);
        }
    }
}