using UnityEngine;

public class Enemy : MonoBehaviour
{
    public float speed = 1.4f;
    public int reward = 10;
    public float health = 3f;
    public float maxHealth = 3f;
    private Transform[] path;
    private int nextPoint;
    private bool dead;

    public void SetPath(Transform[] points) { path = points; nextPoint = 1; }
    public void SetHealth(float multiplier) { health *= multiplier; maxHealth = health; }

    void Update()
    {
        if (dead || path == null || path.Length < 2) return;
        Transform target = path[nextPoint];
        transform.position = Vector3.MoveTowards(transform.position, target.position, speed * Time.deltaTime);
        Vector3 direction = target.position - transform.position;
        if (direction.sqrMagnitude > 0.001f) transform.rotation = Quaternion.LookRotation(direction);
        if (Vector3.Distance(transform.position, target.position) < 0.05f)
        {
            nextPoint++;
            if (nextPoint >= path.Length) ReachEnd();
        }
    }

    public void TakeDamage(float damage)
    {
        if (dead) return;
        health -= damage;
        if (health <= 0) Pop();
    }
    void Pop()
    {
        dead = true;
        if (GameManager.Instance) GameManager.Instance.Earn(reward);
        Destroy(gameObject);
    }
    void ReachEnd()
    {
        dead = true;
        if (GameManager.Instance) GameManager.Instance.LoseLife();
        Destroy(gameObject);
    }
}