using UnityEngine;

public class Tower : MonoBehaviour
{
    public float range = 5f;
    public float fireRate = 1f;
    public float damage = 1f;
    public int cost = 150;
    public Projectile projectilePrefab;
    public Transform firePoint;
    private float cooldown;

    void Update()
    {
        cooldown -= Time.deltaTime;
        Enemy target = FindTarget();
        if (target && cooldown <= 0f)
        {
            cooldown = 1f / Mathf.Max(0.1f, fireRate);
            Shoot(target);
        }
    }

    Enemy FindTarget()
    {
        Enemy[] enemies = FindObjectsOfType<Enemy>();
        Enemy best = null; float bestDistance = range;
        foreach (Enemy e in enemies)
        {
            float d = Vector3.Distance(transform.position, e.transform.position);
            if (d < bestDistance) { best = e; bestDistance = d; }
        }
        return best;
    }

    void Shoot(Enemy target)
    {
        if (!projectilePrefab || !target) return;
        Transform origin = firePoint ? firePoint : transform;
        Projectile p = Instantiate(projectilePrefab, origin.position, Quaternion.identity);
        p.Launch(target, damage);
    }
}