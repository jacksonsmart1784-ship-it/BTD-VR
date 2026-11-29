using UnityEngine;

public class Projectile : MonoBehaviour
{
    public float speed = 12f;
    public float hitRadius = 0.15f;
    private Enemy target;
    private float damage;

    public void Launch(Enemy enemy, float amount) { target = enemy; damage = amount; }
    void Update()
    {
        if (!target) { Destroy(gameObject); return; }
        Vector3 delta = target.transform.position - transform.position;
        transform.position += delta.normalized * speed * Time.deltaTime;
        if (delta.magnitude <= hitRadius + speed * Time.deltaTime)
        {
            target.TakeDamage(damage);
            Destroy(gameObject);
        }
    }
}